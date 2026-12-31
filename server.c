#include "common.h"
#include <pthread.h>
#include <time.h>

/* Polaczone gniazdo klienta: trwaly ClientId, rola, czas ostatniego heartbeat.
 * last_seen uzywa heartbeat_watchdog do wykrywania utraconych workerow.
 * Lista jednokierunkowa przez next. */
typedef struct Client {
    int fd;
    ClientId id;
    ClientRole role;
    time_t last_seen;
    bool busy;
    struct Client *next;
} Client;

/* Rozlaczny zakres maski (skip/limit) przydzielany jednemu workerowi.
 * assigned_worker wazne tylko gdy assigned jest true.
 * done - fragment w calosci sprawdzony, wynik w Job.found. */
typedef struct Fragment {
    JobId job_id;
    uint64_t skip;
    uint64_t limit;
    bool assigned;
    ClientId assigned_worker;
    bool done;
    struct Fragment *next;
} Fragment;

/* Jedno zadanie zlamania hasha.
 * result i found wazne tylko gdy state to JOB_DONE_FOUND lub JOB_DONE_NOT_FOUND.
 * fragments - lista czesci po podziale keyspace, next - kolejka FIFO. */
typedef struct Job {
    JobId id;
    char hash[65];
    char mask[64];
    JobState state;
    bool found;
    char result[128];
    ClientId submitter;
    uint64_t keyspace;
    Fragment *fragments;
    struct Job *next;
} Job;

/* ZASADA BLOKAD:
 * Funkcje registry_* i queue_* NIE blokuja mutexow same.
 * Wywolujacy musi trzymac registry_lock przed registry_*
 * i queue_lock przed queue_*.
 * Zwrocony wskaznik (Client*, Job*) jest wazny tylko do zwolnienia mutexu.
 * Gdy potrzebne sa oba: najpierw queue_lock, potem registry_lock.
 * Odwrotna kolejnosc grozi zakleszczeniem. */

/* Chroni liste Client przed watkami klientow i watkiem heartbeat_watchdog. */
static pthread_mutex_t registry_lock = PTHREAD_MUTEX_INITIALIZER;

/* Chroni kolejke Job (i jej fragmenty) przed watkami klientow.
 * queue_cond sygnalizuje pojawienie sie nowego zadania. */
static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t queue_cond = PTHREAD_COND_INITIALIZER;

/* Podpina fd pod istniejacy Client o id claimed, albo tworzy nowy z nowym ClientId.
 * Wymaga trzymania registry_lock.
 * Zwraca ClientId przypisany temu polaczeniu. */
ClientId registry_identify(int fd, ClientId claimed, ClientRole role);

/* Usuwa z rejestru Client o danym fd, po rozlaczeniu lub bledzie.
 * Wymaga trzymania registry_lock, nie zamyka samego fd. */
void registry_remove(int fd);

/* Ustawia last_seen klienta id na biezacy czas po odebraniu MSG_HEARTBEAT.
 * Wymaga trzymania registry_lock. */
void registry_touch_heartbeat(ClientId id);

/* Szuka w rejestrze Client o danym id.
 * Wymaga trzymania registry_lock.
 * Zwraca wskaznik, albo NULL jesli nie polaczony. */
Client* registry_find_by_id(ClientId id);

/* Obsluguje zgloszenie hash+mask od submittera submitter.
 * Jesli para byla juz policzona (cache w istniejacym Job), zwraca ten Job bez liczenia.
 * Inaczej tworzy nowy Job w stanie JOB_WAITING, dopisuje na koniec FIFO i sygnalizuje queue_cond.
 * Wymaga trzymania queue_lock.
 * Zwraca utworzony lub znaleziony Job. */
Job* queue_submit(const char *hash, const char *mask, ClientId submitter);

/* Zwraca pierwsze w FIFO zadanie w stanie JOB_WAITING, bez usuwania z listy.
 * Wymaga trzymania queue_lock, az do wywolania queue_mark_in_progress,
 * inaczej dwa watki moga dostac to samo zadanie.
 * NULL gdy brak oczekujacych. */
Job* queue_pop_next_waiting(void);

/* Ustawia stan zadania id na JOB_IN_PROGRESS.
 * Wymaga trzymania queue_lock. */
void queue_mark_in_progress(JobId id);

/* Ustawia stan zadania id na JOB_DONE_FOUND lub JOB_DONE_NOT_FOUND i zapisuje result.
 * Zapisany wynik pozwala queue_submit odpowiadac z cache przy kolejnym takim zgloszeniu.
 * Wymaga trzymania queue_lock. */
void queue_mark_done(JobId id, bool found, const char *result);

/* Liczy keyspace dla mask przez hashcat --keyspace i parsuje wyjscie.
 * Nie modyfikuje stanu serwera, tylko zwraca wynik. */
uint64_t compute_keyspace(const char *mask);

/* Dzieli job->keyspace na n_workers rozlacznych przedzialow (skip, limit).
 * Tworzy wezly Fragment, dopisuje do job->fragments. */
void split_into_fragments(Job *job, int n_workers);

/* Oznacza fragment jako przydzielony workerowi worker (assigned, assigned_worker).
 * Wysyla do niego MSG_JOB_ASSIGN z hash, mask, skip, limit z Fragment. */
void assign_fragment_to_worker(Fragment *fragment, ClientId worker);


/* Rozdaje prace wolnym workerom (busy == false).
 * Wolane po: polaczeniu/powrocie workera, wyniku fragmentu, reclaim_fragment, queue_submit gdy nic nie jest w toku.
 * Jesli zaden Job nie jest JOB_IN_PROGRESS: queue_pop_next_waiting, compute_keyspace, split_into_fragments wedlug liczby wolnych workerow, queue_mark_in_progress.
 * Potem assign_fragment_to_worker dla kazdego wolnego workera i kazdego nieprzydzielonego fragmentu, dopoki starcza ktoregos z nich.
 * Gdy fragmentow brakuje, worker czeka wolny na kolejne wywolanie - raz podzielony Job nie jest pozniej dzielony ponownie. */
void dispatch_work(void);

/* Po rozlaczeniu workera disconnected_worker zwalnia jego fragment (assigned = false).
 * Fragment moze zostac przydzielony innemu workerowi przez assign_fragment_to_worker.
 * Modyfikuje Fragment pod queue_lock. */
void reclaim_fragment(ClientId disconnected_worker);

/* Sprawdza czy kazdy Fragment w job->fragments ma done == true.
 * Uzywane do ogloszenia JOB_DONE_NOT_FOUND gdy zaden fragment nie zglosil found.
 * Nie modyfikuje Job. */
bool all_fragments_done(const Job *job);

/* Watek obslugi jednego polaczenia (worker, submitter albo observer).
 * Petla recv_msg, switch po typie, wywolania rejestru, kolejki i brodcastu.
 * Po registry_identify dla workera: dispatch_work.
 * Po registry_identify dla submittera: jesli ma Job zakonczony z niewyslanym wynikiem, wysyla go MSG_JOB_RESULT (jak deliver_result_or_defer).
 * Po MSG_JOB_RESULT od workera: fragment -> done, worker przestaje byc busy, queue_mark_done gdy to byl ostatni brakujacy fragment, potem dispatch_work.
 * Na koncu (blad recv_msg lub rozlaczenie): registry_remove, a dla workera dodatkowo reclaim_fragment i dispatch_work. */
void* client_thread(void *arg);

/* Watek watchdog uruchamiany raz obok petli accept.
 * Cyklicznie spi (np. nanosleep), potem przeglada rejestr pod registry_lock w poszukiwaniu
 * workerow z przeterminowanym last_seen.
 * Dla kazdego: zamyka gniazdo, registry_remove, reclaim_fragment. */
void* heartbeat_watchdog(void *arg);

/* Wysyla MSG_STATE_CHANGE (new_state zadania id) do submittera tego zadania i do wszystkich
 * observerow.
 * Tylko informuje, nie zmienia stanu (to robi queue_mark_in_progress/queue_mark_done). */
void broadcast_state_change(JobId id, JobState new_state);

/* Buduje tekstowy opis stanu systemu: klienci, kolejka zadan, co kazdy worker liczy.
 * Wysyla go przez send_observer_snapshot do wszystkich observerow. */
void broadcast_observer_snapshot(void);

/* Po queue_mark_done sprawdza czy submitter job->submitter jest polaczony.
 * Jesli tak, wysyla mu od razu MSG_JOB_RESULT.
 * Jesli nie, nic nie robi - wynik zostal w Job i trafi do submittera przy jego nastepnym
 * polaczeniu, przez registry_identify w client_thread. */
void deliver_result_or_defer(Job *job);

/* Tworzy gniazdo nasluchujace TCP (bind, listen), petla accept uruchamia client_thread dla
 * kazdego polaczenia, plus jeden watek heartbeat_watchdog na caly czas pracy serwera.
 * Zwraca 0 przy poprawnym zamknieciu, wartosc niezerowa przy bledzie inicjalizacji. */
int main(int argc, char **argv) {
    return 0;
}
