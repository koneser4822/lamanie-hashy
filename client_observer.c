#include "common.h"

/* Wypisuje na standardowe wyjscie snapshot z MSG_OBSERVER_SNAPSHOT: klienci zlecajacy, kolejka zadan, workerzy i co kazdy z nich liczy.
 * Nie modyfikuje tekstu. */
void print_snapshot(const char *snapshot);

/* Wypisuje zmiane stanu job_id na new_state, z MSG_STATE_CHANGE. */
void print_state_change(JobId job_id, JobState new_state);

/* Laczy sie z serwerem, wysyla MSG_HELLO (rola ROLE_OBSERVER, bez trwalego ClientId).
 * Petla: recv_msg, MSG_OBSERVER_SNAPSHOT (przez recv_observer_snapshot) do print_snapshot,
 * MSG_STATE_CHANGE do print_state_change.
 * Zwraca 0 przy poprawnym zamknieciu, wartosc niezerowa przy bledzie polaczenia. */
int main(int argc, char **argv) {
    return 0;
}