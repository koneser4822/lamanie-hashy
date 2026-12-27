#include "common.h"

/* Wysyla naglowek (type + payload_len) a potem payload_len bajtow z payload.
 * Kazda czesc w petli write/send, az do wyslania calosci.
 * Zwraca 0 przy sukcesie, -1 przy pierwszym bledzie write/send. */
int send_msg(int fd, MsgType type, const void *payload, uint32_t payload_len) {
    return -1;
}

/* Czyta naglowek (petla read/recv do skompletowania 8 bajtow), zapisuje typ do *type_out.
 * Jesli payload_len z naglowka przekracza buf_capacity, konczy i zwraca -1.
 * W przeciwnym razie czyta payload do buf i ustawia *payload_len_out.
 * Zwraca 0 przy sukcesie, -1 przy bledzie lub gdy recv zwrocilo 0 w trakcie. */
int recv_msg(int fd, MsgType *type_out, void *buf, uint32_t buf_capacity, uint32_t *payload_len_out) {
    return -1;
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