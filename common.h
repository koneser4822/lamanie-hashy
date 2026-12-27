#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint32_t ClientId;
typedef uint32_t JobId;

/* Typ wiadomosci protokolu, pierwsze pole naglowka ramki. */
typedef enum {
    MSG_HELLO,             /* klient -> serwer, pierwsze polaczenie */
    MSG_ID_ASSIGN,         /* serwer -> klient, nadanie ClientId */
    MSG_JOB_SUBMIT,        /* submitter -> serwer, zgloszenie hash+mask */
    MSG_JOB_ASSIGN,        /* serwer -> worker, przydzial fragmentu */
    MSG_JOB_ABORT,         /* serwer -> worker, przerwij fragment */
    MSG_JOB_RESULT,        /* worker -> serwer, serwer -> submitter, wynik */
    MSG_PROGRESS_REQUEST,  /* submitter -> serwer, zapytanie o postep */
    MSG_PROGRESS_REPLY,    /* serwer -> submitter, odpowiedz z procentem */
    MSG_STATE_CHANGE,      /* serwer -> submitter/obserwator, push */
    MSG_HEARTBEAT,         /* worker -> serwer, sygnal zycia */
    MSG_OBSERVER_SNAPSHOT  /* serwer -> obserwator, stan systemu */
} MsgType;

/* Stan zadania: czeka w kolejce, jest liczone, albo zakonczone. */
typedef enum {
    JOB_WAITING,
    JOB_IN_PROGRESS,
    JOB_DONE_FOUND,
    JOB_DONE_NOT_FOUND
} JobState;

/* Rola klienta z MSG_HELLO.
 * Worker liczy fragmenty, submitter zglasza zadanie i czeka na wynik, observer tylko ogląda stan systemu. */
typedef enum {
    ROLE_SUBMITTER,
    ROLE_WORKER,
    ROLE_OBSERVER
} ClientRole;

/* Payload MSG_HELLO. known_id to ClientId z pliku lokalnego, 0 przy pierwszym polaczeniu. */
typedef struct {
    ClientId known_id;
    ClientRole role;
} HelloPayload;

/* Payload MSG_ID_ASSIGN. id - przydzielony ClientId do zapisania lokalnie przez klienta. */
typedef struct {
    ClientId id;
} IdAssignPayload;

/* Payload MSG_JOB_SUBMIT. hash - szukany SHA-256 jako hex, mask - maska hashcat. */
typedef struct {
    char hash[65];
    char mask[64];
} JobSubmitPayload;

/* Payload MSG_JOB_ASSIGN, jeden fragment zadania job_id.
 * skip i limit to parametry -s/-l dla hashcat, wyznaczaja zakres tego workera. */
typedef struct {
    JobId job_id;
    char hash[65];
    char mask[64];
    uint64_t skip;
    uint64_t limit;
} JobAssignPayload;

/* Payload MSG_JOB_ABORT. job_id - zadanie do natychmiastowego przerwania. */
typedef struct {
    JobId job_id;
} JobAbortPayload;

/* Payload MSG_JOB_RESULT. found - czy fragment dal rozwiazanie, result - odzyskany tekst. */
typedef struct {
    JobId job_id;
    bool found;
    char result[128];
} JobResultPayload;

/* Payload MSG_PROGRESS_REQUEST. job_id - zadanie, ktorego postep sprawdzamy. */
typedef struct {
    JobId job_id;
} ProgressRequestPayload;

/* Payload MSG_PROGRESS_REPLY. percent liczy sie tylko przy state == JOB_IN_PROGRESS. */
typedef struct {
    JobId job_id;
    JobState state;
    double percent;
} ProgressReplyPayload;

/* Payload MSG_STATE_CHANGE. Push info o zmianie stanu job_id na new_state. */
typedef struct {
    JobId job_id;
    JobState new_state;
} StateChangePayload;

/* Payload MSG_HEARTBEAT. client_id - worker nadal aktywny. */
typedef struct {
    ClientId client_id;
} HeartbeatPayload;

/* Wysyla na fd naglowek (type + payload_len) i payload_len bajtow z payload.
 * Petla az do wyslania calosci, nic nie modyfikuje poza gniazdem.
 * Zwraca 0 przy sukcesie, -1 przy bledzie write/send. */
int send_msg(int fd, MsgType type, const void *payload, uint32_t payload_len);

/* Odbiera z fd naglowek (ustawia *type_out) i payload do buf o pojemnosci buf_capacity.
 * Jesli payload nie miesci sie w buf_capacity, nic nie czyta i zwraca -1.
 * Po sukcesie *payload_len_out to faktycznie odebrana dlugosc.
 * Zwraca 0 przy sukcesie, -1 przy bledzie lub rozlaczeniu w trakcie. */
int recv_msg(int fd, MsgType *type_out, void *buf, uint32_t buf_capacity, uint32_t *payload_len_out);

/* Wysyla MSG_OBSERVER_SNAPSHOT z napisem text (zakonczonym '\0') jako payload.
 * Wywoluje send_msg z dlugoscia strlen(text) + 1, zwraca jego wynik. */
int send_observer_snapshot(int fd, const char *text);

/* Odbiera MSG_OBSERVER_SNAPSHOT do text_buf o pojemnosci buf_capacity.
 * Gwarantuje zakonczenie '\0' w granicach bufora.
 * Zwraca 0 przy sukcesie, -1 przy bledzie recv_msg lub innym typie wiadomosci. */
int recv_observer_snapshot(int fd, char *text_buf, uint32_t buf_capacity);

#endif /* COMMON_H */