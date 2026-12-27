#include "common.h"

/* Zapisuje na gniazdo fd najpierw naglowek (type oraz payload_len, w
 * sieciowej kolejnosci bajtow), a nastepnie payload_len bajtow spod
 * payload. Kazdy z dwoch zapisow wykonywany jest w petli obslugujacej
 * czesciowe write/send, az do przeslania wszystkich bajtow danego
 * fragmentu. Nie modyfikuje zawartosci payload ani zadnego stanu poza
 * samym gniazdem fd. Zwraca 0 gdy caly naglowek i payload zostaly
 * wyslane, -1 przy pierwszym bledzie write/send. */
int send_msg(int fd, MsgType type, const void *payload, uint32_t payload_len) {
    return -1;
}

/* Odczytuje z gniazda fd naglowek wiadomosci (petla read/recv az do
 * skompletowania pelnych 8 bajtow: type i payload_len), zapisuje typ do
 * *type_out. Jesli odczytana payload_len przekracza buf_capacity,
 * funkcja przerywa dzialanie i zwraca -1 bez czytania payloadu (aby nie
 * przepelnic bufora wywolujacego). W przeciwnym razie odczytuje
 * payload_len bajtow do buf (ponownie w petli) i ustawia
 * *payload_len_out na faktycznie odczytana dlugosc. Zwraca 0 po
 * skompletowaniu calej wiadomosci, -1 przy bledzie odczytu lub gdy
 * read/recv zwrocilo 0 w trakcie (drugi koniec zamknal polaczenie). */
int recv_msg(int fd, MsgType *type_out, void *buf, uint32_t buf_capacity,
             uint32_t *payload_len_out) {
    return -1;
}

/* Wysyla wiadomosc MSG_OBSERVER_SNAPSHOT, wyliczajac dlugosc payloadu
 * jako strlen(text) + 1 (razem z konczacym '\0') i przekazujac text jako
 * payload do send_msg. Zwraca wynik send_msg bez zmian. */
int send_observer_snapshot(int fd, const char *text) {
    return -1;
}

/* Odbiera wiadomosc poprzez recv_msg do text_buf o pojemnosci
 * buf_capacity, nastepnie sprawdza czy odebrany typ to faktycznie
 * MSG_OBSERVER_SNAPSHOT (jesli nie - zwraca -1) oraz wymusza
 * text_buf[payload_len - 1] = '\0', aby zagwarantowac zakonczenie napisu
 * w granicach bufora niezaleznie od zawartosci przeslanej przez druga
 * strone. Zwraca 0 przy sukcesie, -1 przy bledzie recv_msg lub
 * niezgodnym typie wiadomosci. */
int recv_observer_snapshot(int fd, char *text_buf, uint32_t buf_capacity) {
    return -1;
}