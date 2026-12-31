#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>

/* Wysyla dokladnie len bajtow. Zwraca 0 przy sukcesie, -1 przy bledzie. */
static int send_all(int fd, const void *data, size_t len, int flags) {
    const char *p = data;

    while (len > 0) {
        ssize_t n = send(fd, p, len, flags | MSG_NOSIGNAL);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        p = p + n;
        len = len - (size_t) n;
    }

    return 0;
}

/* Odbiera dokladnie len bajtow. Zwraca 0 przy sukcesie, -1 przy bledzie lub rozlaczeniu. */
static int recv_all(int fd, void *data, size_t len) {
    char *p = data;

    while (len > 0) {
        ssize_t n = recv(fd, p, len, 0);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (n == 0) {
            return -1;
        }

        p = p + n;
        len = len - (size_t) n;
    }

    return 0;
}

/* Wysyla naglowek (type + payload_len) a potem payload_len bajtow z payload.
 * Kazda czesc w petli write/send, az do wyslania calosci.
 * Zwraca 0 przy sukcesie, -1 przy pierwszym bledzie write/send. */
int send_msg(int fd, MsgType type, const void *payload, uint32_t payload_len) {
    uint32_t header[2];
    int flags = 0;

    header[0] = htonl((uint32_t) type);
    header[1] = htonl(payload_len);

    if (payload_len > 0) {
        flags = MSG_MORE;
    }

    if (send_all(fd, header, sizeof(header), flags) < 0) {
        return -1;
    }

    if (send_all(fd, payload, payload_len, 0) < 0) {
        return -1;
    }

    return 0;
}

/* Czyta naglowek (petla read/recv do skompletowania 8 bajtow), zapisuje typ do *type_out.
 * Jesli payload_len z naglowka przekracza buf_capacity, konczy i zwraca -1.
 * W przeciwnym razie czyta payload do buf i ustawia *payload_len_out.
 * Zwraca 0 przy sukcesie, -1 przy bledzie lub gdy recv zwrocilo 0 w trakcie. */
int recv_msg(int fd, MsgType *type_out, void *buf, uint32_t buf_capacity, uint32_t *payload_len_out) {
    uint32_t header[2];
    uint32_t len;

    if (recv_all(fd, header, sizeof(header)) < 0) {
        return -1;
    }

    len = ntohl(header[1]);

    if (len > buf_capacity) {
        return -1;
    }

    if (recv_all(fd, buf, len) < 0) {
        return -1;
    }

    *type_out = (MsgType) ntohl(header[0]);
    *payload_len_out = len;

    return 0;
}

/* Liczy dlugosc jako strlen(text) + 1 i woła send_msg z MSG_OBSERVER_SNAPSHOT i text jako
 * payload. Zwraca wynik send_msg. */
int send_observer_snapshot(int fd, const char *text) {
    return -1;
}

/* Woła recv_msg do text_buf, sprawdza czy typ to MSG_OBSERVER_SNAPSHOT (inaczej -1) i wymusza
 * text_buf[payload_len - 1] = '\0'. Zwraca 0 przy sukcesie, -1 przy bledzie lub zlym typie. */
int recv_observer_snapshot(int fd, char *text_buf, uint32_t buf_capacity) {
    return -1;
}