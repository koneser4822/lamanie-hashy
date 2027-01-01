#include "common.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#define CLIENT_ID_FILE "submitter_id.txt"

typedef struct {
    JobId job_id;
    bool has_job_id;
    bool done;
    pthread_mutex_t lock;
} SubmitState;

static SubmitState state = {
    .job_id = 0,
    .has_job_id = false,
    .done = false,
    .lock = PTHREAD_MUTEX_INITIALIZER
};



/* Czyta z pliku wczesniej zapisany ClientId tego submittera.
 * Nie modyfikuje pliku.
 * Zwraca odczytany ClientId, albo 0 gdy plik nie istnieje. */
ClientId load_client_id(const char *filepath)
{
    int fd = open(filepath, O_RDONLY);
    if (fd < 0) return 0;

    char buf[32];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    if (n <= 0) return 0;
    buf[n] = '\0';
    
    return (ClientId) atoi(buf);
}

/* Zapisuje id do pliku, nadpisujac poprzednia zawartosc.
 * Pozwala load_client_id odczytac go przy kolejnym uruchomieniu. */
void save_client_id(const char *filepath, ClientId id)
{
    int fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;

    char buf[32];
    int len = snprintf(buf, sizeof(buf), "%u\n", id);
    if (len > 0) write(fd, buf, (size_t) len);
    close(fd);
}

/* Czyta od uzytkownika hash i mask zgloszanego zadania do hash_out i mask_out.
 * Nie laczy sie z serwerem, nic poza buforami nie modyfikuje. */
void read_job_from_user(char *hash_out, size_t hash_size, char *mask_out, size_t mask_size)
{
    printf("Enter hash (sha256, hex): ");
    fflush(stdout);

    if (fgets(hash_out, (int)hash_size, stdin) == NULL) hash_out[0] = '\0';
    else
    {
        size_t len = strlen(hash_out);
        if (len > 0 && hash_out[len - 1] == '\n') hash_out[len - 1] = '\0';
    }

    printf("Mask characters:\n");
    printf("?l  lowercase letters\n");
    printf("?u  uppercase letters\n");
    printf("?d  digits\n");
    printf("?s  special characters\n");
    printf("?a  all visible ASCII characters\n");
    printf("Enter mask (for example ?l?l?u?d): ");
    fflush(stdout);

    if (fgets(mask_out, (int)mask_size, stdin) == NULL) mask_out[0] = '\0';
    else
    {
        size_t len = strlen(mask_out);
        if (len > 0 && mask_out[len - 1] == '\n') mask_out[len - 1] = '\0';
    }
}

/* Watek nasluchujacy wiadomosci push z serwera na gniezdzie z arg: MSG_STATE_CHANGE,
 * MSG_JOB_RESULT, MSG_PROGRESS_REPLY.
 * Wypisuje je na standardowe wyjscie.
 * Dziala do rozlaczenia. */
void* server_listener_thread(void *arg)
{
    int fd = *(int *) arg;
    uint8_t buf[256];

    while(1)
    {
        MsgType type;
        uint32_t len;

        if (recv_msg(fd, &type, buf, sizeof(buf), &len) < 0) break;

        if (type == MSG_STATE_CHANGE && len == sizeof(StateChangePayload))
        {
            StateChangePayload p;
            memcpy(&p, buf, sizeof(p));
            
            pthread_mutex_lock(&state.lock);
            state.job_id = p.job_id;
            state.has_job_id = true;
            pthread_mutex_unlock(&state.lock);

            printf("Job %u: new state %d\n", p.job_id, p.new_state);
        }
        else if (type == MSG_PROGRESS_REPLY && len == sizeof(ProgressReplyPayload))
        {
            ProgressReplyPayload p;
            memcpy(&p, buf, sizeof(p));

            if (p.state == JOB_IN_PROGRESS) printf("Job %u in progress, %.1f%%\n", p.job_id, p.percent);
            else printf("Job %u: state %d\n", p.job_id, p.state);
        }
        else if (type == MSG_JOB_RESULT && len == sizeof(JobResultPayload))
        {
            JobResultPayload p;
            memcpy(&p, buf, sizeof(p));

            if (p.found) printf("Plaintext found: %s\n", p.result);
            else printf("No plaintext found for given mask.\n");
        }

        pthread_mutex_lock(&state.lock);
        state.done = true;
        pthread_mutex_unlock(&state.lock);
        break;
    }
    return NULL;
}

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
