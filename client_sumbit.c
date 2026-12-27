#include "common.h"
#include <pthread.h>

/* Czyta z pliku wczesniej zapisany ClientId tego submittera.
 * Nie modyfikuje pliku.
 * Zwraca odczytany ClientId, albo 0 gdy plik nie istnieje. */
ClientId load_client_id(const char *file);

/* Zapisuje id do pliku, nadpisujac poprzednia zawartosc.
 * Pozwala load_client_id odczytac go przy kolejnym uruchomieniu. */
void save_client_id(const char *file, ClientId id);

/* Czyta od uzytkownika hash i mask zgloszanego zadania do hash_out i mask_out.
 * Nie laczy sie z serwerem, nic poza buforami nie modyfikuje. */
void read_job_from_user(char *hash_out, size_t hash_size, char *mask_out, size_t mask_size);

/* Watek nasluchujacy wiadomosci push z serwera na gniezdzie z arg: MSG_STATE_CHANGE,
 * MSG_JOB_RESULT, MSG_PROGRESS_REPLY.
 * Wypisuje je na standardowe wyjscie.
 * Dziala do rozlaczenia. */
void* server_listener_thread(void *arg);

/* Interpretuje polecenie command od uzytkownika (np. pytanie o postep) i w razie potrzeby wysyla na fd odpowiednia wiadomosc, tu MSG_PROGRESS_REQUEST. */
void handle_user_command(int fd, const char *command);

/* Laczy sie z serwerem, odczytuje ClientId przez load_client_id, wysyla MSG_HELLO (rola
 * ROLE_SUBMITTER).
 * Czyta zadanie przez read_job_from_user, wysyla MSG_JOB_SUBMIT.
 * Uruchamia server_listener_thread, w watku glownym czyta polecenia uzytkownika i przekazuje do handle_user_command, az do odebrania wyniku.
 * Zwraca 0 przy poprawnym zamknieciu, wartosc niezerowa przy bledzie polaczenia. */
int main(int argc, char **argv) {
    return 0;
}