# Webserv – Ausführlicher Programmablauf

> Schritt-für-Schritt-Beschreibung jedes Vorgangs, von Programmstart bis zur fertigen HTTP-Response.

---

## Inhaltsverzeichnis

1. [Phase 1 – Programmstart und Initialisierung](#phase-1--programmstart-und-initialisierung)
2. [Phase 2 – Konfigurationsdatei einlesen](#phase-2--konfigurationsdatei-einlesen)
3. [Phase 3 – Server-Socket aufbauen](#phase-3--server-socket-aufbauen)
4. [Phase 4 – Die Hauptschleife (epoll-Event-Loop)](#phase-4--die-hauptschleife-epoll-event-loop)
5. [Phase 5 – Neue Verbindung annehmen](#phase-5--neue-verbindung-annehmen)
6. [Phase 6 – HTTP-Request empfangen und parsen](#phase-6--http-request-empfangen-und-parsen)
7. [Phase 7 – Routing und Response (geplant)](#phase-7--routing-und-response-geplant)
8. [Phase 8 – Statische Datei ausliefern](#phase-8--statische-datei-ausliefern)
9. [Phase 9 – CGI-Request verarbeiten](#phase-9--cgi-request-verarbeiten)
10. [Phase 10 – CGI-Antwort verarbeiten](#phase-10--cgi-antwort-verarbeiten)
11. [Phase 11 – Verbindung beenden oder halten](#phase-11--verbindung-beenden-oder-halten)
12. [Phase 12 – Sauberes Herunterfahren](#phase-12--sauberes-herunterfahren)

---

## Phase 1 – Programmstart und Initialisierung

**Datei:** `src/main.cpp`

### Schritt 1.1 – Argumentprüfung

```
./webserv config/default.conf
```

`main()` erhält `argc` und `argv`. Das Programm erwartet **genau ein Argument** —
den Pfad zur Konfigurationsdatei.

```cpp
if (argc != 2)
{
    std::cerr << "Usage: ./webserv <config_file>" << std::endl;
    return (1);
}
```

Ohne Argument oder mit zu vielen Argumenten → Fehlermeldung auf `stderr` und sofortiger
Abbruch mit Exit-Code `1`.

---

### Schritt 1.2 – Signal-Handler registrieren

```cpp
signal(SIGINT, signal_handler);
```

Sobald der Nutzer **Strg+C** drückt, sendet das Betriebssystem `SIGINT` an den Prozess.
Der Signal-Handler setzt dann das globale Flag:

```cpp
volatile __sig_atomic_t man_interrupt = false;

void signal_handler(int something) {
    man_interrupt = true;   // Nur dieses eine Statement – Signal-Handler müssen minimalistisch sein
    (void)something;        // Unterdrückt "unused parameter"-Warnung
}
```

Das Flag wird in der Hauptschleife abgefragt (`while (man_interrupt == false)`).
Dadurch endet der Server **sauber** nach dem aktuellen epoll-Zyklus, ohne
mitten in einem `send()` oder `recv()` unterbrochen zu werden.

> **Warum `volatile __sig_atomic_t`?**
> Signale können jederzeit eintreffen — auch mitten in einer Berechnung.
> `volatile` zwingt den Compiler, den Wert immer aus dem Speicher zu lesen
> (nie aus einem CPU-Register cachen). `sig_atomic_t` ist der einzige Typ,
> der laut C-Standard atomar aus einem Signal-Handler geschrieben werden darf.

---

## Phase 2 – Konfigurationsdatei einlesen

**Dateien:** `src/ConfigParser.cpp`, `include/ConfigParser.hpp`

### Schritt 2.1 – `ConfigParser::parse()` aufrufen

```cpp
ConfigParser config;
config.parse(argv[1]);   // argv[1] = "config/default.conf"
```

Dieser Aufruf löst die gesamte Konfigurationsverarbeitung aus und kann eine
`ConfigParser::ConfigException` werfen, wenn die Datei fehlerhaft ist.

---

### Schritt 2.2 – Datei lesen

```cpp
std::ifstream file(path.c_str());
if (!file.is_open())
    throw ConfigException("cannot open config file: '" + path + "'");

std::ostringstream buf;
buf << file.rdbuf();     // Gesamten Inhalt in einen String einlesen
std::string src = buf.str();
```

Der **gesamte Dateiinhalt** wird auf einmal in den Arbeitsspeicher geladen.
Das ist bei Konfigurationsdateien unproblematisch — sie sind nie mehrere MB groß.

---

### Schritt 2.3 – Tokenisierung (`tokenize()`)

```
Rohtext → Folge von Token-Objekten
```

Der Tokenizer liest das `src`-String Zeichen für Zeichen durch:

| Eingabe      | Ergebnis                         |
|--------------|----------------------------------|
| `#`          | Alles bis Zeilenende überspringen |
| `\n`         | Zeilenzähler erhöhen (`line++`)  |
| Leerzeichen, Tab | Überspringen                 |
| `{`          | `TOK_OPEN_BRACE` erzeugen        |
| `}`          | `TOK_CLOSE_BRACE` erzeugen       |
| `;`          | `TOK_SEMICOLON` erzeugen         |
| `"..."` oder `'...'` | Wort mit Anführungszeichen |
| Alles andere | `TOK_WORD` – bis zum nächsten Trennzeichen |

Jedes Token speichert zusätzlich die **Zeilennummer**, damit Fehlermeldungen
präzise auf die fehlerhafte Zeile zeigen können:
`"Config error (line 42): unknown directive 'servername'"`

Am Ende wird immer ein `TOK_EOF`-Token angehängt.

**Beispiel:**
```nginx
server {
    listen 8080;
}
```
Wird zu:
```
TOK_WORD("server") TOK_OPEN_BRACE TOK_WORD("listen")
TOK_WORD("8080") TOK_SEMICOLON TOK_CLOSE_BRACE TOK_EOF
```

---

### Schritt 2.4 – Parsen (`runParser()`)

```
Token-Folge → std::vector<ServerBlock>
```

Der Parser verwaltet eine **Position** `_pos` im Token-Array und liest von vorne
nach hinten. Er erwartet null oder mehr `server`-Blöcke bis `TOK_EOF`.

Für jeden `server`-Block:

#### `parseServer()`:
1. Konsumiert `TOK_OPEN_BRACE` (`{`)
2. Liest Direktiven in einer Schleife:
   - `listen` → `parseListenValue("127.0.0.1:8080")` →
     - Bei `host:port` → `srv.host = "127.0.0.1"`, `srv.port = 8080`
     - Bei nur `port` → `srv.host = "0.0.0.0"`, `srv.port = 8080`
     - Port-Bereich 1–65535 geprüft
   - `server_name` → alle folgenden Wörter bis `;` in `srv.server_names`
   - `root` → `srv.root`
   - `client_max_body_size 10M` → `parseSizeValue("10M")` → `10485760` bytes
   - `error_page 404 /errors/404.html` → `srv.error_pages[404] = "/errors/404.html"`
   - `location /cgi-bin` → ruft `parseLocation("/cgi-bin")` auf
3. Konsumiert `TOK_CLOSE_BRACE` (`}`)
4. Prüft: Hat der Block `listen`? → sonst `ConfigException`

#### `parseLocation()`:
1. Setzt `loc.path` auf den übergebenen Pfad
2. Liest alle Location-Direktiven analog zu `parseServer()`
3. `autoindex on` → `loc.autoindex = true`
4. `cgi_ext .py` → prüft führenden Punkt, sonst fügt ihn ein
5. `return 301 /` → `loc.redirect_code = 301`, `loc.redirect_url = "/"`
6. Unbekannte Direktiven → Warnung auf `stderr`, keine Exception

---

### Schritt 2.5 – Ergebnis: `_servers`-Vektor

```cpp
const std::vector<ServerBlock>& servers = config.getServers();
std::cout << "Config loaded: " << servers.size() << " server block(s)." << std::endl;
```

Für `config/default.conf` mit 3 Server-Blöcken:
```
Config loaded: 3 server block(s).
```

---

## Phase 3 – Server-Socket aufbauen

**Datei:** `src/Server.cpp`

### Schritt 3.1 – Socket erstellen (Konstruktor)

```cpp
Server server(server_address, config);
```

Im Konstruktor:
```cpp
_server_fd = socket(AF_INET, SOCK_STREAM, 0);
```

- `AF_INET` → IPv4
- `SOCK_STREAM` → TCP (zuverlässig, verbindungsorientiert)
- Ergebnis: ein File Descriptor für den Listening-Socket

---

### Schritt 3.2 – epoll-Instanz erstellen (`epollSetup()`)

```cpp
_epoll_fd = epoll_create1(0);
```

`epoll` ist der Linux-Kernel-Mechanismus für effizientes I/O-Multiplexing.
Ein einziger epoll-Deskriptor überwacht **beliebig viele** File Descriptors
(Sockets, Pipes, etc.) gleichzeitig.

Danach: Server-Socket bei epoll registrieren:
```cpp
epoll_event server_event;
server_event.events = EPOLLIN;          // Benachrichtigung wenn lesbar (= neue Verbindung)
server_event.data.fd = _server_fd;
epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _server_fd, &server_event);
```

---

### Schritt 3.3 – Socket binden und lauschen (`createServer()`)

```cpp
// Schneller Neustart: Port sofort wieder nutzbar nach Server-Absturz
int opt = 1;
setsockopt(_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

// An IP:Port binden
bind(_server_fd, (struct sockaddr*)&_server_address, sizeof(_server_address));

// Lauschen (Kernel-Warteschlange für 100 eingehende Verbindungen)
listen(_server_fd, MAX_CLIENT_AMOUNT);

// Non-blocking setzen
fcntl(_server_fd, F_SETFL, O_NONBLOCK);
```

**Warum `SO_REUSEADDR`?**
Ohne diese Option wartet der Kernel nach dem Beenden des Servers bis zu 2 Minuten
im `TIME_WAIT`-Zustand. Mit `SO_REUSEADDR` kann der Port sofort wieder belegt werden.

**Warum `O_NONBLOCK`?**
`accept()` würde ohne dieses Flag blockieren, wenn keine neue Verbindung vorliegt.
Da wir epoll benutzen (das uns genau dann aufweckt, wenn `accept()` etwas hat),
ist es eigentlich unnötig zu warten — `O_NONBLOCK` gibt Sicherheit für den Fehlerfall.

---

## Phase 4 – Die Hauptschleife (epoll-Event-Loop)

**Datei:** `src/Server.cpp` — `epollLoop()`

```cpp
while (server_status == true && man_interrupt == false)
{
    server_status = server.epollLoop();
}
```

`epollLoop()` wird **unendlich oft** aufgerufen, bis:
- `man_interrupt == true` (SIGINT/Strg+C) → sauberer Exit
- `server_status == false` (interner Fehler) → Exit mit Code 1

---

### Schritt 4.1 – `epoll_wait()` — Warten auf Events

```cpp
int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, -1);
```

- **Blockiert** den Prozess vollständig (schläft, verbraucht 0% CPU)
- Wacht auf, sobald **mindestens ein** registrierter FD bereit ist
- `n` = Anzahl der Events die gerade vorliegen
- `-1` = kein Timeout (unbegrenzt warten)

Das Betriebssystem füllt das `events[]`-Array mit den bereit-gemeldeten FDs.

---

### Schritt 4.2 – Events verarbeiten

```cpp
for (int i = 0; i < n; i++)
{
    int epoll_notified_fd = events[i].data.fd;

    if (epoll_notified_fd == _server_fd)
        this->acceptClient();       // Neue Verbindung
    else
        this->handleClient(_client_map[events[i].data.fd]);  // Bestehender Client
}
```

Der Server unterscheidet zwei Fälle:

| FD = `_server_fd` | Ein **neuer Client** will sich verbinden |
|---|---|
| FD = irgendein anderer | Ein **bestehender Client** hat Daten geschickt (oder eine CGI-Pipe hat Output) |

Exceptions aus `handleClient()` werden abgefangen und auf `stderr` ausgegeben,
damit ein fehlerhafter Client den Server nicht zum Absturz bringt.

---

## Phase 5 – Neue Verbindung annehmen

**Datei:** `src/Server.cpp` — `acceptClient()`

### Schritt 5.1 – `accept()` aufrufen

```cpp
int client_fd = accept(this->_server_fd, NULL, NULL);
```

Das Betriebssystem:
1. Nimmt die erste wartende Verbindung aus der Kernel-Warteschlange
2. Erstellt einen **neuen Socket** für genau diese Verbindung
3. Gibt den File Descriptor zurück

`_server_fd` lauscht weiter — er bleibt offen und kann weitere Verbindungen annehmen.

### Schritt 5.2 – Client-Socket non-blocking setzen

```cpp
fcntl(client_fd, F_SETFL, O_NONBLOCK);
```

Ohne `O_NONBLOCK` würde `recv()` blockieren, bis Daten da sind.
Da wir epoll benutzen (der uns aufweckt wenn Daten da sind), wäre das Blockieren
ein Fehler — es würde den gesamten Server blockieren und keine anderen Clients
bedienen lassen.

### Schritt 5.3 – Bei epoll registrieren

```cpp
epoll_event event;
event.events = EPOLLIN;         // Benachrichtigen wenn lesbar (= Client schickt Daten)
event.data.fd = client_fd;
epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &event);
```

Von jetzt an wird dieser Client-FD im nächsten `epoll_wait()` gemeldet,
wenn der Client Daten schickt.

### Schritt 5.4 – Client-Objekt anlegen (`new_client()`)

```cpp
Client new_cli;
new_cli._client_fd = fd;
_client_map.insert(std::make_pair(fd, new_cli));
```

Ein neues `Client`-Struct wird in der Map `_client_map[fd]` gespeichert.
Dieses Objekt hält den gesamten Zustand dieser Verbindung:
- Empfangspuffer
- HTTP-Parser-Zustand
- Keep-Alive-Flag
- CGI-Prozessinformationen

---

## Phase 6 – HTTP-Request empfangen und parsen

**Datei:** `src/Server.cpp` — `handleClient()`, `src/HttpParser.cpp`

### Schritt 6.1 – Daten empfangen (`recv()`)

```cpp
char buf[4096] = {0};
ssize_t rval = recv(fd, buf, sizeof(buf) - 1, 0);
```

`recv()` liest **bis zu** 4096 Bytes vom Socket-Buffer des Betriebssystems.
Da der Socket non-blocking ist, gibt `recv()` sofort zurück.

- `rval > 0` → `rval` Bytes wurden empfangen
- `rval == 0` → Client hat die Verbindung **sauber** geschlossen (`FIN`-Paket)
- `rval < 0` → Fehler (z.B. Verbindung abgebrochen)

Bei `rval <= 0`:
```cpp
remove_client(fd);   // FD aus epoll entfernen, Socket schließen, aus _client_map löschen
return;
```

> **Wichtig:** Ein einzelner `recv()`-Aufruf kann einen unvollständigen HTTP-Request
> liefern. Zum Beispiel kann der Header über zwei separate `recv()`-Aufrufe kommen.
> Deshalb brauchen wir den inkrementellen Parser.

---

### Schritt 6.2 – Bytes an den Parser übergeben (`feed()`)

```cpp
cli.parser.feed(buf, static_cast<size_t>(rval));
```

`feed()` hängt die neuen Bytes an den internen Puffer `raw_` an:
```cpp
raw_.append(data, len);
process();   // Zustandsmaschine starten
```

---

### Schritt 6.3 – Zustandsmaschine `process()`

Die Zustandsmaschine läuft in einer `while(true)`-Schleife durch alle Zustände:

```
                  ┌─────────────────────────────────┐
                  │     Neuer Request               │
                  └──────────────┬──────────────────┘
                                 ▼
                    ┌────────────────────────┐
                    │  PS_REQUEST_LINE       │  "GET /index.html HTTP/1.1\r\n"
                    └────────────┬───────────┘
                                 │ parse_request_line()
                                 ▼
                    ┌────────────────────────┐
                    │  PS_HEADERS            │  "Host: ...\r\nContent-Length: 42\r\n\r\n"
                    └────────────┬───────────┘
                                 │ parse_headers()
                    ┌────────────┴────────────────────────────┐
                    ▼                                         ▼
        ┌────────────────────────┐          ┌────────────────────────┐
        │ PS_BODY_CONTENT_LENGTH │          │  PS_BODY_CHUNKED       │
        └────────────┬───────────┘          └────────────┬───────────┘
                     │                                   │
                     └────────────────┬──────────────────┘
                                      ▼
                         ┌────────────────────────┐
                         │      PS_COMPLETE       │
                         └────────────────────────┘
```

---

#### Zustand 1: `parse_request_line()`

Sucht `\r\n` im Puffer. Falls noch nicht vorhanden → `return false` (mehr Daten abwarten).

```
"GET /search?q=hello HTTP/1.1\r\n"
  │    │              │
  │    │              └── req_.version = "HTTP/1.1"
  │    └── req_.uri.path = "/search"
  │         req_.uri.raw_query = "q=hello"
  │         req_.uri.query["q"] = "hello"  (nach percent-decode)
  └── req_.method = "GET"
```

**URI-Verarbeitung:**
- `parse_uri("/search?q=hello%20world")`:
  1. Trennt bei `?` → path = `/search`, raw_query = `q=hello%20world`
  2. `percent_decode("/search")` → `/search` (keine Kodierung)
  3. `parse_query_string("q=hello%20world")`:
     - Teilt bei `&`
     - `percent_decode("hello%20world")` → `"hello world"`
     - Ergebnis: `query["q"] = "hello world"`

**Validierung:**
- Methode nicht in {GET, POST, DELETE, PUT, HEAD, OPTIONS, PATCH} → 501
- Version nicht HTTP/1.0 oder HTTP/1.1 → 501
- URI leer oder beginnt nicht mit `/` → 400

---

#### Zustand 2: `parse_headers()`

Liest Header-Zeile für Header-Zeile bis zur Leerzeile `\r\n`:

```
"Host: localhost:8080\r\n"
"Content-Type: application/json\r\n"
"Content-Length: 42\r\n"
"\r\n"
```

**Normalisierung:**
- Key: `to_lower()` → `"content-type"` (HTTP ist case-insensitiv)
- Value: `trim()` → führende/nachfolgende Leerzeichen entfernt

**Header-Folding** (veraltetes RFC-Feature, trotzdem unterstützt):
```
"X-Long-Header: part1\r\n"
"    continued\r\n"       ← Beginnt mit Leerzeichen
```
→ `headers["x-long-header"] = "part1 continued"`

**Doppelte Header:**
```
"Accept: text/html\r\n"
"Accept: application/json\r\n"
```
→ `headers["accept"] = "text/html, application/json"` (RFC 7230 §3.2.2)

**Body-Entscheidung am Ende der Header:**
- `transfer-encoding: chunked` → `PS_BODY_CHUNKED`
- `content-length: N` → `bytes_remaining_ = N` → `PS_BODY_CONTENT_LENGTH`
- Sonst → `PS_COMPLETE` (kein Body, typisch für GET)

---

#### Zustand 3a: `parse_body_content_length()`

Wartet bis genau `content_length` Bytes im Puffer sind:

```cpp
if (raw_.size() >= bytes_remaining_) {
    req_.body = raw_.substr(0, bytes_remaining_);
    raw_.erase(0, bytes_remaining_);
    state_ = PS_COMPLETE;
}
```

Kann über mehrere `recv()`-Aufrufe verteilt ankommen.
Kein Extra-Speicheraufwand — der Puffer wird direkt eingetragen.

---

#### Zustand 3b: `parse_body_chunked()`

**Chunked Transfer Encoding** (RFC 7230 §4.1) — typisch für POST von Formularen:

```
a\r\n             ← Chunk-Größe in Hex: 10 Bytes
0123456789\r\n    ← 10 Bytes Daten
5\r\n             ← Nächster Chunk: 5 Bytes
hello\r\n
0\r\n             ← Letzter Chunk (Größe 0)
\r\n              ← Ende
```

Für jeden Chunk:
1. Lese Größen-Zeile (hexadezimal)
2. Prüfe Overflow: `body.size() + chunk_size > MAX_BODY_SIZE` → 413
3. Hänge Chunk-Daten an `req_.body` an
4. Chunk-Größe 0 → `PS_COMPLETE`

---

### Schritt 6.4 – Request vollständig?

```cpp
if (cli.parser.is_complete())      // state_ == PS_COMPLETE
{
    HttpRequest request = cli.parser.request();
    this->respond(cli, fd);
}
else if (cli.parser.has_error())   // state_ == PS_ERROR
{
    // Fehler-Response senden (TODO: 400/413/501)
}
// else: Warte auf weitere recv()-Aufrufe
```

---

## Phase 7 – Routing und Response (geplant)

**Datei:** `src/Server.cpp` — `respond()` (Judiths Version in Arbeit)

Sobald der Request vollständig ist, beginnt das **Routing**:

### Schritt 7.1 – Richtigen Server-Block finden

```cpp
const ServerBlock* srv = _config->matchServer(
    request.headers["host"],   // z.B. "localhost"
    _server_address.sin_port   // 8080
);
```

`matchServer()` sucht in dieser Reihenfolge:
1. **Exakter Match:** `server_name == "localhost"` **und** Port passt → dieser Block
2. **Port-Fallback:** Erster Block der auf diesem Port lauscht
3. **NULL:** Kein Block auf diesem Port (sollte nie passieren, da wir ja schon lauschen)

**Beispiel mit virtuellen Hosts (beide auf Port 8080):**
```
Request: Host: test.local
→ matchServer("test.local", 8080)
→ Findet Server-Block mit server_name "test.local"
→ Gibt diesen Block zurück (nicht den mit "localhost")
```

---

### Schritt 7.2 – Passenden Location-Block finden

```cpp
const LocationBlock* loc = _config->findLocation(*srv, request.uri.path);
```

**Longest-Prefix-Match** — der spezifischste Treffer gewinnt:

```
URI: /cgi-bin/calc.py
Locations: "/", "/cgi-bin", "/files"

"/":        passt (Präfix von /cgi-bin/calc.py), Länge 1
"/cgi-bin": passt (Präfix von /cgi-bin/calc.py), Länge 8
"/files":   passt nicht

→ Gewinner: "/cgi-bin" (Länge 8 > 1)
```

**Grenzfall:** `/cgi` würde **nicht** `/cgi-bin/calc.py` matchen,
weil nach dem Präfix kein `/` folgt. Das verhindert falsche Treffer.

---

### Schritt 7.3 – HTTP-Methode prüfen

```cpp
// Ist "GET" in loc->allowed_methods?
bool allowed = false;
for (size_t i = 0; i < loc->allowed_methods.size(); ++i)
    if (loc->allowed_methods[i] == request.method) { allowed = true; break; }

if (!allowed)
    // → 405 Method Not Allowed senden
```

---

### Schritt 7.4 – Redirect prüfen

```cpp
if (loc->redirect_code != 0)
{
    // "HTTP/1.1 301 Moved Permanently\r\nLocation: /\r\n\r\n"
    // → Verbindung schließen/halten
    return;
}
```

---

### Schritt 7.5 – Vollständigen Dateipfad berechnen

```cpp
std::string root = loc->root.empty() ? srv->root : loc->root;
std::string fullPath = root + request.uri.path;
// z.B. "/var/www/html" + "/index.html" = "/var/www/html/index.html"
```

---

### Schritt 7.6 – Datei/Verzeichnis prüfen (`stat()`)

```cpp
struct stat st;
stat(fullPath.c_str(), &st);

if (Datei nicht gefunden)       → 404 Not Found
if (S_ISDIR(st.st_mode))        → Verzeichnis:
    if (loc->autoindex)          → Directory Listing generieren
    else if (loc->index nicht leer)
        fullPath += "/" + loc->index   → nochmal stat() mit index.html
    else                         → 403 Forbidden
```

---

## Phase 8 – Statische Datei ausliefern

### Schritt 8.1 – Datei öffnen und lesen

```cpp
std::ifstream file(fullPath.c_str(), std::ifstream::binary);
// Datei in string einlesen
std::ostringstream body_stream;
body_stream << file.rdbuf();
std::string body = body_stream.str();
```

### Schritt 8.2 – MIME-Typ bestimmen

Anhand der Dateiendung:

| Endung | MIME-Typ |
|--------|----------|
| `.html`, `.htm` | `text/html` |
| `.css` | `text/css` |
| `.js` | `application/javascript` |
| `.json` | `application/json` |
| `.png` | `image/png` |
| `.jpg`, `.jpeg` | `image/jpeg` |
| `.pdf` | `application/pdf` |
| Unbekannt | `application/octet-stream` |

### Schritt 8.3 – HTTP-Response zusammenbauen

```
HTTP/1.1 200 OK\r\n
Content-Type: text/html\r\n
Content-Length: 1234\r\n
Connection: close\r\n
\r\n
<html>...</html>
```

### Schritt 8.4 – Response senden

```cpp
send(fd, response.c_str(), response.size(), 0);
```

Für große Dateien: `send()` kann weniger Bytes schicken als angefordert
(Kernel-Buffer voll). In diesem Fall muss die Verbindung in epoll mit
`EPOLLOUT` registriert werden und der Rest beim nächsten `EPOLLOUT`-Event
gesendet werden (nicht-blockierend).

---

## Phase 9 – CGI-Request verarbeiten

**Datei:** `src/cgi/cgi_public_functions.cpp`

### Schritt 9.1 – CGI-Erkennung

```cpp
bool CgiHandler::isCgiRequest(const std::string& fullPath)
```

Prüft ob der URI-Pfad mit der konfigurierten CGI-Extension endet (z.B. `.py`).

---

### Schritt 9.2 – Dateien validieren (`validateCgiFiles()`)

Prüft:
- Existiert das Skript auf Disk?
- Hat der Interpreter (`/usr/bin/python3`) Ausführungsrechte (`-x`)?
- Hat das Skript Leserechte (`-r`)?

---

### Schritt 9.3 – Pipes erstellen

```cpp
int child_to_parent[2];   // CGI schreibt Antwort → Server liest
int parent_to_child[2];   // Server schreibt POST-Body → CGI liest

pipe(parent_to_child);
pipe(child_to_parent);
```

Jede `pipe()` erstellt **zwei File Descriptors**:
- `[0]` = Lese-Ende (Read End)
- `[1]` = Schreib-Ende (Write End)

```
Server (Parent)                    CGI-Skript (Child)
       │                                   │
       │──parent_to_child[1]──WRITE──────►│[0] STDIN
       │                                   │
       │◄─child_to_parent[0]──READ────────│[1] STDOUT
```

---

### Schritt 9.4 – `fork()` aufrufen

```cpp
pid_t pid = fork();
```

`fork()` erzeugt eine **exakte Kopie** des laufenden Prozesses.
Beide Prozesse laufen danach **parallel** weiter:

- `pid == 0` → Wir sind im **Kindprozess** (CGI-Skript läuft hier)
- `pid > 0` → Wir sind im **Elternprozess** (Server läuft weiter)
- `pid < 0` → `fork()` fehlgeschlagen (zu wenig Ressourcen)

---

### Schritt 9.5 – Kindprozess: Pipes umleiten und `execve()`

```cpp
if (pid == 0) // Kindprozess
{
    // Stdout → Pipe zum Parent umleiten
    dup2(child_to_parent[1], STDOUT_FILENO);
    // Stdin ← Pipe vom Parent umleiten
    dup2(parent_to_child[0], STDIN_FILENO);

    // Alle unnötigen FDs schließen
    close(parent_to_child[0]); close(parent_to_child[1]);
    close(child_to_parent[0]); close(child_to_parent[1]);

    // Umgebungsvariablen aufbauen
    std::map<std::string,std::string> envMap = CgiHandler::buildEnv(req);
    char** env  = envMapToChar(envMap);
    char** argv = buildArgv(scriptPath, interpreterPath);

    // Prozess ersetzen: ab jetzt läuft das Python-Skript
    execve("/usr/bin/python3", argv, env);

    // execve() kehrt nur bei Fehler zurück
    perror("execve");
    _exit(127);  // Sofort beenden, OHNE Parent-Cleanup zu triggern
}
```

**Warum `dup2()`?**
`dup2(old_fd, new_fd)` macht `new_fd` zu einem Duplikat von `old_fd`.
Danach ist `STDOUT_FILENO` (fd 1) mit dem Schreib-Ende der Pipe verbunden.
Alles was das Python-Skript auf `print()` ausgibt, landet jetzt in der Pipe.

**Warum `_exit()` statt `exit()`?**
`exit()` führt `atexit()`-Handler aus und leert alle `stdio`-Puffer des Elternprozesses.
`_exit()` beendet den Prozess sofort — die Pipe-Puffer werden durch `close()` geleert.

---

### Schritt 9.6 – Elternprozess: Pipes verwalten

```cpp
// FDs schließen die der Elternprozess nicht braucht
close(child_to_parent[1]);   // Parent schreibt nicht in seine eigene Pipe
close(parent_to_child[0]);   // Parent liest nicht von der Pipe zum Child

// Pipe-Enden non-blocking setzen!
set_nonblocking(parent_to_child[1]);  // Write-Ende
set_nonblocking(child_to_parent[0]);  // Read-Ende
```

**Warum das Schließen wichtig ist:**
Wenn der Elternprozess `child_to_parent[1]` (Schreib-Ende) offen hält,
bekommt das Kind nie ein `EOF` auf seiner Seite — der Read-Aufruf würde ewig blockieren.

**Bei POST-Requests:**
```cpp
if (req.method == "POST" && !req.body.empty())
{
    client.cgiState.parent_out = parent_to_child[1];  // FD aufheben
    client._state = CGI_WRITING;   // Zustand: Body an CGI schreiben
}
else
{
    close(parent_to_child[1]);     // GET: kein Body → sofort EOF an Kind
    client._state = CGI_READING;   // Direkt auf Antwort warten
}
```

**CGI-Pipe-FDs bei epoll registrieren:**
```cpp
// Pipe-Lese-Ende registrieren: wann ist die CGI-Antwort fertig?
_client_map[cli->cgi.parent_in] = cli;
addToEpoll(cli->cgi.parent_in, EPOLLIN);

// Wenn POST: Pipe-Schreib-Ende registrieren: wann kann POST-Body gesendet werden?
if (cli->cgi.parent_out != -1)
{
    _client_map[cli->cgi.parent_out] = cli;
    addToEpoll(cli->cgi.parent_out, EPOLLOUT);
}
```

Jetzt wacht `epoll_wait()` auch auf CGI-Pipes. Das CGI läuft **parallel** zum
Event-Loop — der Server bedient währenddessen andere Clients.

---

### Schritt 9.7 – POST-Body an CGI schreiben (`CGI_WRITING`)

Im nächsten `epollLoop()`-Durchlauf meldet `epoll` `EPOLLOUT` auf dem
Schreib-Pipe-FD → der Server schreibt den POST-Body chunk-weise:

```cpp
ssize_t written = write(
    client.cgiState.parent_out,
    req.body.c_str() + client.cgiState.bytes_written,
    remaining_bytes
);
client.cgiState.bytes_written += written;

if (alles geschrieben)
{
    close(client.cgiState.parent_out);   // EOF-Signal an CGI
    client.cgiState.parent_out = -1;
    client._state = CGI_READING;
}
```

---

## Phase 10 – CGI-Antwort verarbeiten

**Datei:** `src/cgi/cgi_output_parsing.cpp`

### Schritt 10.1 – CGI-Output lesen (`CGI_READING`)

`epoll` meldet `EPOLLIN` auf dem Read-Pipe-FD:

```cpp
std::string raw_output = CgiHandler::readCgiOutput(client.cgiState.parent_in);
```

Liest alle verfügbaren Bytes aus der Pipe (`read()` in einer Schleife bis `EAGAIN`).

### Schritt 10.2 – Header und Body trennen (`parseCgiOutput()`)

```cpp
bool CgiHandler::parseCgiOutput(const std::string& cgi_output, CgiResponse& cgi_response)
```

Sucht die Leerzeile zwischen CGI-Headern und Body:
- Zuerst `\r\n\r\n` (korrekt nach RFC)
- Fallback: `\n\n` (viele Scripts schreiben nur `\n`)

```
Content-Type: text/html\r\n           ← CGI-Header-Block
Status: 200 OK\r\n
\r\n
<html>Hello World</html>              ← Body
```

---

### Schritt 10.3 – CGI-Header parsen (`parseHeaderBlock()`)

```cpp
bool CgiHandler::parseHeaderBlock(const std::string& HeaderBlock, CgiResponse& cgi_response)
```

Liest jeden Header des CGI-Scripts:

**Besonderheiten:**
- `Status: 200 OK` → wird **nicht** in die Header-Map eingetragen, sondern in
  `cgi_response.statusCode = 200`, `cgi_response.statusMessage = "OK"`
- `Content-Type: text/html` → Pflichtfeld (oder `Location:`)!
  Fehlt es → 502 Bad Gateway
- Keys werden lowercase normalisiert
- `\r` am Zeilenende wird manuell entfernt (viele Scripts schreiben nur `\n`)

**Validierung von `Content-Type`** (`isValidContentType()`):
- Muss `type/subtype` Format haben
- Kein Leerzeichen innerhalb des Media-Types
- Genau ein `/` im Type-Teil
- Optional: `; parameter=value` Suffix

**Kein `Status:`-Header vom Script:**
```cpp
if (cgi_response.statusCode == 0)    // Script hat keinen Status angegeben
{
    if (hasLocation)
        cgi_response.statusCode = 302;  // Redirect
    else
        cgi_response.statusCode = 200;  // Normaler Erfolg
}
```

---

### Schritt 10.4 – CGI-Response → HTTP-Response (`CgiToHttpResponse()`)

```cpp
HttpResponse CgiHandler::CgiToHttpResponse(const CgiResponse& cgi_response)
```

Baut die endgültige HTTP-Response zusammen:

```
HTTP/1.1 200 OK\r\n
Content-Type: text/html\r\n
Content-Length: 22\r\n
\r\n
<html>Hello World</html>
```

`Content-Length` wird aus `cgi_response.body.size()` berechnet —
nicht aus dem, was das Script angegeben hat (Sicherheit gegen fehlerhafte Scripts).

### Schritt 10.5 – Kindprozess aufräumen (`waitpid()`)

```cpp
int status;
waitpid(client.cgiState.pid, &status, WNOHANG);
```

`WNOHANG` = nicht blockieren. Falls das Kind noch läuft → später nochmal probieren.
Ohne `waitpid()` wird der Kindprozess zum **Zombie-Prozess** (Eintrag in der
Prozesstabelle bleibt, auch nach Beendigung).

---

## Phase 11 – Verbindung beenden oder halten

### Schritt 11.1 – `Connection: keep-alive` prüfen

```cpp
std::string connection = request.headers["connection"];
bool keep_alive = (connection == "keep-alive" ||
                   (request.version == "HTTP/1.1" && connection != "close"));
```

**HTTP/1.1:** Keep-Alive ist der **Standard**. Verbindung bleibt offen,
der Client kann sofort den nächsten Request schicken.

**HTTP/1.0:** Verbindung wird standardmäßig **geschlossen** nach jeder Response.

### Schritt 11.2a – Keep-Alive: Weitermachen

```cpp
cli._last_activity = timestamp();   // Zeitstempel aktualisieren
cli.parser = HttpParser();          // Parser zurücksetzen für nächsten Request
cli._state = WAITING_FOR_REQUEST;   // Zustand zurücksetzen
// epoll-FD bleibt registriert → nächster Request kommt automatisch
```

### Schritt 11.2b – Verbindung schließen (`remove_client()`)

```cpp
void Server::remove_client(int fd)
{
    epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);  // Aus epoll entfernen
    close(_client_map[fd]._client_fd);               // Socket schließen (TCP FIN)
    _client_map.erase(fd);                           // Aus Map löschen
}
```

`close()` auf einem TCP-Socket sendet automatisch ein `FIN`-Paket an den Client,
was ihm signalisiert, dass keine weiteren Daten kommen.

---

## Phase 12 – Sauberes Herunterfahren

### Schritt 12.1 – SIGINT empfangen (Strg+C)

```
Signal-Handler → man_interrupt = true
```

### Schritt 12.2 – Hauptschleife endet

```cpp
while (server_status == true && man_interrupt == false)
{
    server_status = server.epollLoop();
}
// man_interrupt == true → Schleife verlassen
```

Der aktuelle `epoll_wait()`-Aufruf kann durch das Signal unterbrochen werden
(`errno == EINTR`). In diesem Fall gibt `epoll_wait()` `-1` zurück.

### Schritt 12.3 – Destruktoren aufräumen

```cpp
Server::~Server()
{
    if (_server_fd != -1) close(_server_fd);  // Listening-Socket schließen
    if (_epoll_fd != -1)  close(_epoll_fd);   // epoll-Instanz schließen
}
```

Alle Client-Sockets werden durch die Destruktoren der `Client`-Objekte in
`_client_map` geschlossen (sobald die Map destruiert wird).

```
Server listening on 127.0.0.1:8080
^C
Server successfully shutting down.
```

---

## Zusammenfassung: Lebenszyklus eines Requests

```
Browser schickt GET /index.html HTTP/1.1
          │
          ▼
   TCP-Verbindung aufbauen (3-Way-Handshake: SYN, SYN-ACK, ACK)
          │
          ▼
   epoll meldet EPOLLIN auf _server_fd
          │
          ▼
   acceptClient() → neuen Client-FD erstellen, in _client_map speichern
          │
          ▼
   epoll meldet EPOLLIN auf client_fd
          │
          ▼
   handleClient() → recv() → HttpParser::feed() → PS_COMPLETE
          │
          ▼
   respond():
     matchServer("localhost", 8080) → ServerBlock gefunden
     findLocation(*srv, "/index.html") → Location "/" gefunden
     Method-Check: GET erlaubt ✓
     fullPath = "/var/www/html/index.html"
     stat() → Datei existiert ✓
     isCgiRequest? → Nein (kein .py)
          │
          ▼
   Statische Datei lesen → MIME-Type bestimmen → Response aufbauen
          │
          ▼
   send(fd, "HTTP/1.1 200 OK\r\n...") → Response zum Browser
          │
          ▼
   Connection: close → remove_client(fd) → TCP-Verbindung beendet

Browser zeigt index.html an
```
