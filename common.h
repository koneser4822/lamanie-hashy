#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>

typedef uint32_t ClientId;
typedef uint32_t JobId;

/* Typ wiadomosci protokolu, zapisywany jako pierwsze pole naglowka ramki. */
typedef enum {
    MSG_HELLO,             /* klient -> serwer, pierwsze polaczenie */
    MSG_ID_ASSIGN,         /* serwer -> klient, nadanie lub potwierdzenie ClientId */
    MSG_JOB_SUBMIT,        /* submitter -> serwer, zgloszenie hash+mask do zlamania */
    MSG_JOB_ASSIGN,        /* serwer -> worker, przydzial fragmentu zadania */
    MSG_JOB_ABORT,         /* serwer -> worker, polecenie przerwania biezacego fragmentu */
    MSG_JOB_RESULT,        /* worker -> serwer oraz serwer -> submitter, wynik zadania */
    MSG_PROGRESS_REQUEST,  /* submitter -> serwer, zapytanie o procent wykonania */
    MSG_PROGRESS_REPLY,    /* serwer -> submitter, odpowiedz z procentem wykonania */
    MSG_STATE_CHANGE,      /* serwer -> submitter/obserwator, powiadomienie push o zmianie stanu */
    MSG_HEARTBEAT,         /* worker -> serwer, sygnal aktywnosci */
    MSG_OBSERVER_SNAPSHOT  /* serwer -> obserwator, pelny opis stanu systemu */
} MsgType;

/* Stan pojedynczego zadania (Job) w cyklu zycia: oczekuje w kolejce,
 * jest liczone przez workerow, lub zostalo zakonczone jednym z dwoch
 * mozliwych wynikow. */
typedef enum {
    JOB_WAITING,
    JOB_IN_PROGRESS,
    JOB_DONE_FOUND,
    JOB_DONE_NOT_FOUND
} JobState;

/* Rola klienta zadeklarowana przy MSG_HELLO, decyduje jak serwer go
 * traktuje (worker dostaje zadania, submitter zglasza je i czeka na
 * wynik, observer dostaje tylko powiadomienia o stanie systemu). */
typedef enum {
    ROLE_SUBMITTER,
    ROLE_WORKER,
    ROLE_OBSERVER
} ClientRole;

/* Payload wiadomosci MSG_HELLO. known_id to ClientId odczytany wczesniej
 * z lokalnego pliku klienta (0 jesli klient laczy sie pierwszy raz). */
typedef struct {
    ClientId known_id;
    ClientRole role;
} HelloPayload;

/* Payload wiadomosci MSG_ID_ASSIGN. id to ClientId nadany przez serwer
 * (nowy, albo potwierdzenie known_id z HelloPayload), ktory klient ma
 * zapisac lokalnie i przesylac przy kolejnych polaczeniach. */
typedef struct {
    ClientId id;
} IdAssignPayload;

/* Payload wiadomosci MSG_JOB_SUBMIT. hash to szukany skrot SHA-256 w
 * postaci hex (zakonczony '\0'), mask to maska hashcat opisujaca
 * przestrzen mozliwych tekstow jawnych. */
typedef struct {
    char hash[65];
    char mask[64];
} JobSubmitPayload;

/* Payload wiadomosci MSG_JOB_ASSIGN. Opisuje jeden fragment zadania
 * job_id: hash i mask jak w JobSubmitPayload, skip i limit to parametry
 * przekazywane do hashcat (-s/-l) wyznaczajace rozlaczny zakres
 * przestrzeni maski przydzielony temu workerowi. */
typedef struct {
    JobId job_id;
    char hash[65];
    char mask[64];
    uint64_t skip;
    uint64_t limit;
} JobAssignPayload;

/* Payload wiadomosci MSG_JOB_ABORT, wskazuje ktore zadanie worker ma
 * natychmiast przerwac (inny worker juz znalazl rozwiazanie). */
typedef struct {
    JobId job_id;
} JobAbortPayload;

/* Payload wiadomosci MSG_JOB_RESULT. found mowi czy w przeszukanym
 * fragmencie znaleziono rozwiazanie, result zawiera odzyskany tekst
 * jawny (wazny tylko gdy found jest prawda). */
typedef struct {
    JobId job_id;
    bool found;
    char result[128];
} JobResultPayload;

/* Payload wiadomosci MSG_PROGRESS_REQUEST, identyfikuje zadanie ktorego
 * postep interesuje submittera. */
typedef struct {
    JobId job_id;
} ProgressRequestPayload;

/* Payload wiadomosci MSG_PROGRESS_REPLY. percent ma znaczenie wylacznie
 * gdy state rowna sie JOB_IN_PROGRESS i oznacza procent sprawdzonych
 * dotychczas fragmentow przestrzeni maski. */
typedef struct {
    JobId job_id;
    JobState state;
    double percent;
} ProgressReplyPayload;

/* Payload wiadomosci MSG_STATE_CHANGE, powiadamia submittera lub
 * obserwatora ze zadanie job_id przeszlo do stanu new_state, bez
 * koniecznosci odpytywania serwera. */
typedef struct {
    JobId job_id;
    JobState new_state;
} StateChangePayload;

/* Payload wiadomosci MSG_HEARTBEAT, potwierdza serwerowi ze worker
 * client_id nadal zyje i pracuje. */
typedef struct {
    ClientId client_id;
} HeartbeatPayload;

/* Wysyla jedna wiadomosc protokolu na gniazdo fd: naglowek zlozony z typu
 * i dlugosci payloadu, nastepnie payload_len bajtow danych spod payload.
 * Obsluguje czesciowe zapisy w petli, az do wyslania calosci. Nie
 * modyfikuje danych wejsciowych. Zwraca 0 po poprawnym wyslaniu calej
 * wiadomosci, -1 jesli write/send zwrocilo blad. */
int send_msg(int fd, MsgType type, const void *payload, uint32_t payload_len);

/* Odbiera jedna wiadomosc protokolu z gniazda fd: najpierw naglowek, z
 * ktorego pochodzi *type_out oraz dlugosc payloadu, nastepnie sam
 * payload, zapisywany do bufora buf (ktorego pojemnosc okresla
 * buf_capacity). Jesli odebrana dlugosc payloadu przekracza
 * buf_capacity, funkcja nie zapisuje nic do buf i zwraca -1, aby
 * uniknac przepelnienia bufora wywolujacego. Po powrocie
 * *payload_len_out zawiera faktyczna liczbe zapisanych bajtow. Zwraca 0
 * po poprawnym odebraniu calej wiadomosci, -1 przy bledzie odczytu lub
 * gdy druga strona zamknela polaczenie w trakcie odbierania. */
int recv_msg(int fd, MsgType *type_out, void *buf, uint32_t buf_capacity, uint32_t *payload_len_out);

/* Wysyla wiadomosc MSG_OBSERVER_SNAPSHOT, ktorej payload to napis text
 * zakonczony '\0' o zmiennej dlugosci (opis stanu klientow, kolejki
 * zadan i workerow). Wewnetrznie wywoluje send_msg z dlugoscia
 * strlen(text) + 1. Zwraca 0/-1 jak send_msg. */
int send_observer_snapshot(int fd, const char *text);

/* Odbiera wiadomosc MSG_OBSERVER_SNAPSHOT do bufora text_buf o pojemnosci
 * buf_capacity, gwarantujac ze odebrany napis jest zakonczony '\0' w
 * granicach bufora. Zwraca 0/-1 jak recv_msg; -1 takze gdy odebrany typ
 * wiadomosci nie jest MSG_OBSERVER_SNAPSHOT. */
int recv_observer_snapshot(int fd, char *text_buf, uint32_t buf_capacity);

#endif /* COMMON_H */