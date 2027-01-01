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
void handle_user_command(int fd, const char *command)
{
    if (strcmp(command, "status") != 0) return;

    pthread_mutex_lock(&state.lock);
    bool have_id = state.has_job_id;
    JobId id = state.job_id;
    pthread_mutex_unlock(&state.lock);

    if (!have_id)
    {
        printf("Job is not known yet\n");
        return;
    }

    ProgressRequestPayload p;
    p.job_id = id;
    send_msg(fd, MSG_PROGRESS_REQUEST, &p, sizeof(p));
}

/* Laczy sie z serwerem, odczytuje ClientId przez load_client_id, wysyla MSG_HELLO (rola
 * ROLE_SUBMITTER).
 * Czyta zadanie przez read_job_from_user, wysyla MSG_JOB_SUBMIT.
 * Uruchamia server_listener_thread, w watku glownym czyta polecenia uzytkownika i przekazuje do handle_user_command, az do odebrania wyniku.
 * Zwraca 0 przy poprawnym zamknieciu, wartosc niezerowa przy bledzie polaczenia. */
int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: %s <server address> <port>\n", argv[0]);
        return 1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) 
    {
        perror("socket");
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("connect");
        close(fd);
        return 1;
    }

    ClientId known_id = load_client_id(CLIENT_ID_FILE);

    HelloPayload hello;
    hello.known_id = known_id;
    hello.role = ROLE_SUBMITTER;
    if (send_msg(fd, MSG_HELLO, &hello, sizeof(hello)) < 0)
    {
        fprintf(stderr, "failed to send MSG_HELLO\n");
        close(fd);
        return 1;
    }

    MsgType type;
    IdAssignPayload id_assign;
    uint32_t len;
    if (recv_msg(fd, &type, &id_assign, siezof(id_assign), &len) < 0 || type != MSG_ID_ASSIGN || len != sizeof(id_assign))
    {
        fprintf(stderr, "Failed to receive MSG_ID_ASSIGN\n");
        close(fd);
        return 1;
    }

    if (id_assign.id != known_id) save_client_id(CLIENT_ID_FILE, id_assign.id);

    JobSubmitPayload job;
    read_job_from_user(job.hash, sizeof(job.hash), job.mask, sizeof(job.mask));

    if (send_msg(fd, MSG_JOB_SUBMIT, &job, sizeof(job)) < 0)
    {
        fprintf(stderr, "Failed to send MSG_JOB_SUBMIT\n");
        close(fd);
        return 1;
    }

    pthread_t listener;
    pthread_create(&listener, NULL, server_listener_thread, &fd);

    printf("Availavble commands:\n");
    printf("status - check job progress\n");

    char line[256];
    while(1)
    {
        pthread_mutex_lock(&state.lock);
        bool finished = state.done;
        pthread_mutex_unlock(&state.lock);

        if (finished) break;
        if (fgets(line, sizeof(line), stdin) == NULL) break;

        size_t cmd_len = strlen(line);
        if (cmd_len > 0 && line[cmd_len - 1] == '\n') line[cmd_len - 1] = '\0';

        handle_user_command(fd, line);
    }
    pthread_join(listener, NULL);
    close(fd);
    return 0;
}