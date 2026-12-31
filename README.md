# Łamanie hashy - projekt na laboratorium z przedmiotu Sieci Komputerowe 2

## Opis

Klient zgłasza chęć odszyfrowania tekstu, zaszyfrowanego za pomocą funkcji SHA-256. Klient wysyła do serwera: hash = `250d414a1ba1733fd74485ae610e5e774fadfa67088bd6754bb5b9955d64c9a8` oraz maskę np. `?l?l?u?d`.

- `?l` – małe litery
- `?u` – duże litery
- `?d` – cyfry
- `?s` – znaki specjalne np. `!`, `@`
- `?a` – wszystkie widoczne znaki ASCII

Serwer obsługuje zgłoszenia według kolejki FIFO.

Serwer dzieli zadanie między kilku klientów-pracowników, którzy zajmą się znalezieniem początkowego tekstu, z którego powstał hash. Serwer wyznacza rozmiar przestrzeni maski (`hashcat --keyspace`) i przydziela każdemu pracownikowi rozłączny zakres przez parametry `-s` (skip) i `-l` (limit), tak aby zakresy nie nakładały się i razem pokrywały całą maskę.

Klient-pracownik uruchamia program hashcat, a po znalezieniu rozwiązania informuje serwer o sukcesie i przekazuje rozwiązanie. Gdy jeden z pracowników znajdzie rozwiązanie, serwer rozsyła pozostałym pracownikom tego zadania komunikat przerwania.

Serwer po otrzymaniu rozwiązania lub po stwierdzeniu, że go nie znaleziono, przydziela pracownikom kolejne zadanie czekające w kolejce, oraz wysyła wynik do klienta zlecającego zadanie. W przypadku kiedy klient zlecający nie jest już podłączony, serwer wyśle odpowiedź po ponownym połączeniu klienta.

Do rozpoznania klienta służy stały identyfikator nadany przez serwer, który klient zapisuje lokalnie do pliku i okazuje przy kolejnych połączeniach. Serwer nie usuwa zlecenia po odesłaniu odpowiedzi - przechowuje przy nim wynik, więc ponowne zgłoszenie tej samej pary hash+maska obsługuje natychmiast z pamięci, bez ponownego liczenia.

Jeżeli klient-pracownik rozłączy się w trakcie pracy, jego niedokończony fragment wraca do puli i zostaje przydzielony ponownie, tak aby możliwe było jego jak najszybsze wykonanie. Pracownicy cyklicznie wysyłają sygnał aktywności, po którego zaniku serwer uznaje pracownika za utraconego. Spóźnione komunikaty, dotyczące zakończonego już zadania, serwer ignoruje. Wynik „nie znaleziono“ serwer ogłasza dopiero wtedy, gdy wszystkie fragmenty danej maski zostały ukończone, co gwarantuje sprawdzenie całej przestrzeni mimo awarii pracowników.

Zmiany stanu zlecenia (nierozpoczęte -> w toku oraz w toku -> zakończone) serwer przesyła klientowi automatycznie, bez cyklicznego odpytywania. O procent wykonania (procent sprawdzonych fragmentów) klient może dopytać serwer na żądanie użytkownika.

Klient-obserwator po podłączeniu się będzie wyświetlał informację o: klientach zlecających zadanie, kolejce zadań, klientach-pracownikach, nad czym dany klient-pracownik pracuje oraz o znalezieniu rozwiązań.

Wszystkie programy działają w konsoli, projekt nie zawiera GUI.
