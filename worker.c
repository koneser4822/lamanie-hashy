#include "common.h"
#include <pthread.h>
#include <unistd.h>

/* Czyta z pliku wczesniej zapisany ClientId tego workera.
 * Nie modyfikuje pliku.
 * Zwraca odczytany ClientId, albo 0 gdy plik nie istnieje. */
ClientId load_client_id(const char *file);

/* Zapisuje id do pliku, nadpisujac poprzednia zawartosc.
 * Pozwala load_client_id odczytac go przy kolejnym uruchomieniu. */
void save_client_id(const char *file, ClientId id);

/* Watek wysylajacy co jakis czas MSG_HEARTBEAT na gniazdo z arg (np. co kilka sekund przez sleep).
 * Dziala do konca procesu lub rozlaczenia. */
void* heartbeat_sender_thread(void *arg);

/* Uruchamia hashcat (fork+exec) z hash, mask oraz zakresem skip/limit jako -s/-l.
 * Nie czeka na zakonczenie.
 * Zwraca pid procesu, do pozniejszego sprawdzenia lub przerwania. */
pid_t start_hashcat(const char *hash, const char *mask, uint64_t skip, uint64_t limit);

/* Nieblokujaco sprawdza stan procesu pid (waitpid WNOHANG + odczyt wyniku hashcat).
 * Znaleziono rozwiazanie: zapisuje je do plaintext_out, zwraca 1.
 * Zakonczony bez rozwiazania: zwraca 0.
 * Nadal dziala: zwraca 0, nic nie zapisuje.
 * Blad sprawdzenia: zwraca -1. */
int check_hashcat_result(pid_t pid, char *plaintext_out, size_t out_size);

/* Zabija proces hashcat o danym pid po odebraniu MSG_JOB_ABORT dla jego zadania. */
void abort_hashcat(pid_t pid);

/* Laczy sie z serwerem, odczytuje ClientId przez load_client_id, wysyla MSG_HELLO (rola ROLE_WORKER).
 * Po MSG_ID_ASSIGN z nowym id zapisuje je przez save_client_id.
 * Uruchamia heartbeat_sender_thread.
 * Glowna petla: na MSG_JOB_ASSIGN uruchamia start_hashcat w osobnym watku (zeby rownoczesnie sluchac MSG_JOB_ABORT), potem wysyla MSG_JOB_RESULT z wynikiem check_hashcat_result.
 * Zwraca 0 przy poprawnym zamknieciu, wartosc niezerowa przy bledzie polaczenia. */
int main(int argc, char **argv) {
    return 0;
}