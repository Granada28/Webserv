# Webserv – Technische Dokumentation (Deutsch)

> Vollständige Beschreibung des Programmablaufs, aller Klassen und Funktionen.

---

## Inhaltsverzeichnis

1. [Projektübersicht](#1-projektübersicht)
2. [Programmstart – `main()`](#2-programmstart--main)
3. [Konfigurationsparser – `ConfigParser`](#3-konfigurationsparser--configparser)
4. [Datenstrukturen – `ServerBlock` & `LocationBlock`](#4-datenstrukturen--serverblock--locationblock)
5. [Server & Event-Loop – `Server`](#5-server--event-loop--server)
6. [Client-Verwaltung – `Client`](#6-client-verwaltung--client)
7. [HTTP-Parser – `HttpParser`](#7-http-parser--httpparser)
8. [CGI-Handler – `CgiHandler`](#8-cgi-handler--cgihandler)
9. [Gesamtablauf als Sequenzdiagramm](#9-gesamtablauf-als-sequenzdiagramm)
10. [Konstanten & Definitionen](#10-konstanten--definitionen)
11. [Bekannte Baustellen & TODOs](#11-bekannte-baustellen--todos)

---

## 1. Projektübersicht

Webserv ist ein HTTP/1.1-konformer Webserver in C++98, der ähnlich wie NGINX funktioniert.
Das Projekt besteht aus drei logischen Schichten:

```
┌─────────────────────────────────────────────────┐
│  Konfigurationsschicht   ConfigParser            │
│  Liest .conf-Datei → ServerBlock/LocationBlock   │
├─────────────────────────────────────────────────┤
│  Netzwerkschicht         Server                  │
│  epoll-Event-Loop, Socket, Client-Verwaltung     │
├─────────────────────────────────────────────────┤
│  Protokollschicht        HttpParser + CgiHandler │
│  HTTP-Request parsen, Response aufbauen, CGI     │
└─────────────────────────────────────────────────┘
```

**Wichtigste Designprinzipien:**
- Kein blockierender I/O — alle Sockets und Pipes sind `O_NONBLOCK`
- Ein einziger `epoll`-Deskriptor überwacht alle File Descriptors
- Der Server stürzt bei keinem HTTP-Request ab (robuste Fehlerbehandlung)
- Standard: C++98, keine Smart Pointer, kein `auto`

---

## 2. Programmstart – `main()`

**Datei:** `src/main.cpp`

`main()` ist der Einstiegspunkt und orchestriert den gesamten Startup.

### Ablauf

```
main(argc, argv)
 │
 ├─ 1. Argumentprüfung
 │      argc != 2  →  Fehlermeldung + return 1
 │
 ├─ 2. ConfigParser::parse(argv[1])
 │      Liest die .conf-Datei und füllt _servers-Vektor
 │      Bei Fehler: ConfigParser::ConfigException → return 1
 │
 ├─ 3. Signal-Handler registrieren
 │      signal(SIGINT, signal_handler)
 │      Setzt globales Flag: man_interrupt = true
 │
 ├─ 4. Server-Socket aufbauen
 │      sockaddr_in aus ersten ServerBlock (servers[0])
 │      Server server(server_address, config)
 │      server.epollSetup()   → epoll_fd anlegen
 │      server.createServer() → bind() + listen() + O_NONBLOCK
 │
 └─ 5. Hauptschleife
        while (server_status == true && man_interrupt == false)
            server.epollLoop()
        Bei server_status == false → return 1
        Bei SIGINT → "Server successfully shutting down."
```

### Signal-Handler

```cpp
volatile __sig_atomic_t man_interrupt = false;

void signal_handler(int something) {
    man_interrupt = true;  // Nur Flag setzen – kein komplexer Code!
    (void)something;
}
```

> **Warum `volatile __sig_atomic_t`?**
> Signal-Handler können jederzeit den normalen Code unterbrechen.
> `volatile` verhindert, dass der Compiler den Wert in einem Register zwischenspeichert.
> `sig_atomic_t` garantiert atomaren Zugriff ohne Race Conditions.

---

## 3. Konfigurationsparser – `ConfigParser`

**Dateien:** `include/ConfigParser.hpp`, `src/ConfigParser.cpp`

Der `ConfigParser` liest eine NGINX-ähnliche Konfigurationsdatei und baut daraus
eine Liste von `ServerBlock`-Objekten auf. Er arbeitet in drei Phasen:
**Lesen → Tokenisieren → Parsen.**

### 3.1 `parse(path)` — Einstiegspunkt

```cpp
void ConfigParser::parse(const std::string& path)
```

1. Öffnet die Datei mit `std::ifstream` → bei Fehler: `ConfigException`
2. Liest den gesamten Inhalt in einen `std::string`
3. Ruft `tokenize(src)` auf
4. Setzt `_pos = 0` und ruft `runParser()` auf → befüllt `_servers`

---

### 3.2 `tokenize(src)` — Lexer

```cpp
void ConfigParser::tokenize(const std::string& src)
```

Wandelt den rohen Text in eine Folge von `Token`-Objekten um.
Token-Typen (intern, `private`):

| `TokenType`       | Zeichen/Kontext             |
|-------------------|-----------------------------|
| `TOK_WORD`        | Jedes Wort / Bezeichner     |
| `TOK_OPEN_BRACE`  | `{`                         |
| `TOK_CLOSE_BRACE` | `}`                         |
| `TOK_SEMICOLON`   | `;`                         |
| `TOK_EOF`         | Ende der Eingabe            |

**Besonderheiten:**
- `#`-Kommentare werden vollständig übersprungen (bis Zeilenende)
- Zeilenummern werden mitgezählt → präzise Fehlermeldungen: `"Config error (line 42): ..."`
- Anführungszeichen (`"` oder `'`) erlauben Wörter mit Leerzeichen

---

### 3.3 `runParser()` — Top-Level-Parser

```cpp
std::vector<ServerBlock> ConfigParser::runParser()
```

Erwartet null oder mehr `server { }` Blöcke und gibt sie als Vektor zurück.
Wirft `ConfigException` wenn:
- Ein Token kommt, das nicht `server` ist
- Die Datei keine Server-Blöcke enthält

---

### 3.4 `parseServer()` — Server-Block-Parser

```cpp
ServerBlock ConfigParser::parseServer()
```

Parst einen vollständigen `server { ... }` Block.

| Direktive               | Was passiert                                            |
|-------------------------|---------------------------------------------------------|
| `listen`                | `parseListenValue()` → füllt `srv.host` + `srv.port`   |
| `server_name`           | Mehrere Namen in `srv.server_names` gespeichert         |
| `root`                  | Pfad in `srv.root`                                      |
| `client_max_body_size`  | `parseSizeValue()` → Bytes in `srv.client_max_body_size`|
| `error_page`            | Code + Pfad in `srv.error_pages[code]`                  |
| `location`              | Ruft `parseLocation(pfad)` auf                          |
| Unbekannte Direktive    | Warnung auf `stderr`, danach ignoriert                  |

**Pflicht:** `listen` muss vorhanden sein → sonst `ConfigException`.

---

### 3.5 `parseLocation(path)` — Location-Block-Parser

```cpp
LocationBlock ConfigParser::parseLocation(const std::string& path)
```

Parst einen `location <pfad> { ... }` Block.

| Direktive               | Effekt                                                  |
|-------------------------|---------------------------------------------------------|
| `allowed_methods`       | Validiert (GET/POST/DELETE) → `loc.allowed_methods`     |
| `root`                  | `loc.root`                                              |
| `index`                 | `loc.index` (Standard-Datei für Verzeichnisse)          |
| `autoindex`             | `on` → `true`, `off` → `false`                          |
| `upload_store`          | `loc.upload_store` (Upload-Zielverzeichnis)             |
| `cgi_pass`              | `loc.cgi_pass` (Interpreter, z.B. `/usr/bin/python3`)   |
| `cgi_ext`               | `loc.cgi_ext` (z.B. `.py`, führender Punkt erzwungen)   |
| `client_max_body_size`  | `loc.client_max_body_size`                              |
| `return`                | Code + URL → `loc.redirect_code` + `loc.redirect_url`  |

---

### 3.6 Hilfs-Funktionen (statisch, dateilokal)

#### `parseSizeValue(raw, line)`
Wandelt `"10M"`, `"512K"`, `"2G"` in Bytes (`size_t`) um.
Wirft `ConfigParser::ConfigException` bei ungültigem Format.

#### `parseListenValue(raw, line, host, port)`
Parst `"127.0.0.1:8080"` oder nur `"8080"`.
Prüft Port-Range 1–65535.

#### `makeError(msg, line)`
Formatiert Fehlermeldungen: `"Config error (line 42): ..."`

---

### 3.7 Routing-Methoden (öffentlich)

#### `matchServer(host, port)`
```cpp
const ServerBlock* ConfigParser::matchServer(const std::string& host, int port) const
```
Wählt den passenden `ServerBlock` für eine eingehende Verbindung:
1. Sucht exakten Match: `server_name == host` **und** `port == port`
2. Fallback: erster Block, der auf `port` lauscht
3. Gibt `NULL` zurück, wenn kein Block auf diesem Port konfiguriert ist

Entspricht dem NGINX-Prinzip des **virtuellen Hostings** (mehrere Websites auf einem Port).

#### `findLocation(srv, uri_path)`
```cpp
const LocationBlock* ConfigParser::findLocation(const ServerBlock& srv,
                                                 const std::string& uri_path) const
```
Sucht den passendsten `LocationBlock` per **Longest-Prefix-Match**:
- `/cgi-bin/test.py` matcht zuerst `/cgi-bin`, dann `/`
- Der längste passende Präfix gewinnt
- Gibt `NULL` zurück, wenn kein Location-Block passt

---

## 4. Datenstrukturen – `ServerBlock` & `LocationBlock`

**Datei:** `include/ConfigParser.hpp`

### `LocationBlock`

Repräsentiert einen einzelnen `location { }` Block.

```cpp
struct LocationBlock {
    std::string              path;                  // z.B. "/cgi-bin", "/"
    std::string              root;                  // überschreibt Server-Root
    std::vector<std::string> allowed_methods;       // {"GET","POST","DELETE"}
    std::string              index;                 // Standard-Datei für Verzeichnisse
    bool                     autoindex;             // Directory Listing (Standard: false)
    std::string              upload_store;          // Upload-Zielverzeichnis
    std::string              cgi_pass;              // Interpreter, z.B. "/usr/bin/python3"
    std::string              cgi_ext;               // Dateiendung, z.B. ".py"
    std::string              redirect_url;          // Ziel-URL für `return`-Direktive
    int                      redirect_code;         // HTTP-Statuscode (0 = kein Redirect)
    size_t                   client_max_body_size;  // 0 = von ServerBlock erben
};
```

**Standardwerte** (Konstruktor): `autoindex=false`, `redirect_code=0`, `client_max_body_size=0`

---

### `ServerBlock`

Repräsentiert einen einzelnen `server { }` Block (einen virtuellen Host).

```cpp
struct ServerBlock {
    int                        port;                  // Port für bind()
    std::string                host;                  // IP-Adresse (Standard: "0.0.0.0")
    std::vector<std::string>   server_names;          // Verglichen mit HTTP Host:-Header
    std::string                root;                  // Standard-Document-Root
    std::map<int, std::string> error_pages;           // z.B. 404 -> "/errors/404.html"
    size_t                     client_max_body_size;  // Standard: 1 MB (1048576 Bytes)
    std::vector<LocationBlock> locations;             // Alle location-Blöcke dieses Servers
};
```

**Standardwerte** (Konstruktor): `port=80`, `host="0.0.0.0"`, `client_max_body_size=1048576`

---

## 5. Server & Event-Loop – `Server`

**Dateien:** `include/Server.hpp`, `src/Server.cpp`

Die `Server`-Klasse ist das Herzstück des Servers. Sie verwaltet den epoll-basierten
Event-Loop und alle verbundenen Clients.

### Membervariablen

| Variable         | Typ                   | Beschreibung                           |
|------------------|-----------------------|----------------------------------------|
| `_server_fd`     | `int`                 | Listening-Socket                       |
| `_epoll_fd`      | `int`                 | epoll-Instanz                          |
| `_server_address`| `sockaddr_in`         | Gebundene Adresse + Port               |
| `_client_map`    | `std::map<int,Client>`| Alle aktiven Verbindungen (fd → Client)|
| `_events`        | `epoll_event[100]`    | Event-Buffer für epoll_wait            |
| `_last_sweep`    | `timespec`            | Zeitstempel letzter Timeout-Sweep      |
| `_config`        | `const ConfigParser*` | Zeiger auf geparste Konfiguration      |

---

### 5.1 `createServer()` — Socket aufbauen

```cpp
bool Server::createServer()
```

1. `setsockopt(SO_REUSEADDR)` → schneller Neustart ohne "Address already in use"
2. `bind()` → Socket an IP:Port binden
3. `listen(MAX_CLIENT_AMOUNT)` → Warteschlange für eingehende Verbindungen
4. `fcntl(O_NONBLOCK)` → Server-Socket non-blocking setzen

---

### 5.2 `epollSetup()` — epoll initialisieren

```cpp
bool Server::epollSetup()
```

1. `epoll_create1(0)` → neuen epoll-Deskriptor erstellen
2. `epoll_ctl(EPOLL_CTL_ADD)` → Server-Socket für `EPOLLIN`-Events registrieren

---

### 5.3 `epollLoop()` — Hauptschleife

```cpp
bool Server::epollLoop()
```

Dies ist die zentrale Schleife, die einmal pro Iteration von `main()` aufgerufen wird.

```
epollLoop()
 │
 ├─ epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, -1)
 │   Blockiert, bis mindestens ein Event vorliegt
 │
 └─ for (i = 0; i < n; i++)
       │
       ├─ event.fd == _server_fd?
       │    → acceptClient()  (neue Verbindung annehmen)
       │
       └─ sonst:
            → handleClient(_client_map[fd])  (Daten von bestehendem Client)
```

> **Timeout-Sweep** (TODO): Geplant ist eine regelmäßige Prüfung aller Clients
> auf Inaktivität (z.B. alle 10 Sekunden), um tote Verbindungen zu schließen.

---

### 5.4 `acceptClient()` — Neue Verbindung annehmen

```cpp
int Server::acceptClient()
```

1. `accept()` → neuen Client-Socket erstellen
2. `fcntl(O_NONBLOCK)` → Client-Socket non-blocking
3. `epoll_ctl(EPOLL_CTL_ADD)` → Client-Socket in epoll registrieren (`EPOLLIN`)
4. `new_client(fd)` → `Client`-Objekt in `_client_map` anlegen

Gibt `-1` bei Fehler zurück, sonst den Client-fd.

---

### 5.5 `handleClient(cli)` — Request empfangen & verarbeiten

```cpp
void Server::handleClient(Client& cli)
```

1. `recv(fd, buf, 4096)` → Daten lesen
   - Gibt ≤ 0 zurück → Verbindung geschlossen → `remove_client(fd)`
2. `cli.parser.feed(buf, rval)` → Bytes an HTTP-Parser übergeben
3. `cli.parser.is_complete()`?
   - `true` → `respond(cli, fd)` aufrufen
   - `false` → auf mehr Daten warten
   - `has_error()` → Fehler protokollieren

---

### 5.6 `respond(cli, fd)` — Response senden *(Stub)*

```cpp
bool Server::respond(Client& cli, int fd)
```

> **Aktueller Stand:** Noch ein Test-Stub. Sendet `HTTP/1.1 200 OK\r\n\r\n`
> und versucht danach `TEST_FILE` (`config/test_htmls/index_test.html`) zu öffnen.

**Geplantes vollständiges Routing** (laut TODO-Kommentaren im Code):
```
respond(cli, fd)
 ├─ cfg.matchServer(Host-Header, port)  → const ServerBlock*
 ├─ cfg.findLocation(srv, uri_path)     → const LocationBlock*
 ├─ Method-Check gegen loc.allowed_methods → 405 wenn nicht erlaubt
 ├─ fullPath = (loc.root || srv.root) + uri_path
 ├─ stat(fullPath): 404 wenn nicht vorhanden
 ├─ CGI-Check: uri endet mit loc.cgi_ext → CgiHandler::startProcess()
 └─ sonst: statische Datei servieren
```

---

### 5.7 `new_client(fd)` / `remove_client(fd)`

```cpp
void Server::new_client(int fd)
void Server::remove_client(int fd)
```

- `new_client`: Legt ein neues `Client`-Objekt in `_client_map[fd]` an
- `remove_client`: Entfernt den fd aus epoll (`EPOLL_CTL_DEL`), schließt den Socket,
  löscht den Eintrag aus `_client_map`

---

## 6. Client-Verwaltung – `Client`

**Datei:** `include/Client.hpp`

`Client` ist ein einfaches Datenbehälter-Struct (kein Verhalten, nur Zustand).
Jede TCP-Verbindung entspricht einem `Client`-Objekt in `Server::_client_map`.

### Felder

| Feld             | Typ            | Bedeutung                                   |
|------------------|----------------|---------------------------------------------|
| `parser`         | `HttpParser`   | Zustandsmaschine für den HTTP-Request       |
| `_client_fd`     | `int`          | Socket File Descriptor dieser Verbindung    |
| `keep_alive`     | `bool`         | `Connection: keep-alive` aus dem Request    |
| `_buffer`        | `char[4096]`   | Raw-Empfangspuffer                          |
| `_input_buffer`  | `std::string`  | Akkumulierter Eingabe-String                |
| `_output_buffer` | `std::string`  | Noch zu sendende Response-Bytes             |
| `_state`         | `ClientState`  | Zustand der Verbindung (siehe unten)        |
| `_last_activity` | `timespec`     | Zeitstempel letzter Aktivität (Timeouts)    |
| `cgiState`       | `CgiState`     | CGI-Prozess-Zustand (Pipes, PID, Timeout)   |
| `HttpResponse`   | `HttpResponse` | Fertig gebaute HTTP-Response                |
| `ServerBlock`    | `const ServerBlock&` | Verweis auf passenden ServerBlock     |

### `ClientState` — Verbindungszustand

```cpp
enum ClientState {
    WAITING_FOR_REQUEST,  // Warten auf HTTP-Request-Daten
    CGI_WRITING,          // POST-Body wird an CGI-Stdin geschrieben
    CGI_READING,          // CGI-Stdout wird ausgelesen
    SENDING_RESPONSE,     // HTTP-Response wird an Client gesendet
    CONNECTION_CLOSED     // Verbindung wurde beendet
};
```

### `CgiState` — CGI-Prozessinfo

| Feld              | Typ          | Bedeutung                                       |
|-------------------|--------------|-------------------------------------------------|
| `pid`             | `pid_t`      | PID des CGI-Kindprozesses (-1 = keiner aktiv)  |
| `parent_out`      | `int`        | Write-Ende der Pipe zum CGI-Stdin (POST-Body)   |
| `parent_in`       | `int`        | Read-Ende der Pipe vom CGI-Stdout (Antwort)     |
| `bytes_written`   | `size_t`     | Fortschritts-Zähler für non-blocking Write      |
| `start_time`      | `timespec`   | Startzeitpunkt (für 504-Timeout-Erkennung)      |
| `is_active`       | `bool`       | Schnell-Flag: läuft gerade ein CGI-Prozess?     |
| `script_path`     | `std::string`| Absoluter Pfad zur .py/.php-Datei               |
| `interpreter_path`| `std::string`| Pfad zum Interpreter, z.B. `/usr/bin/python3`   |

---

## 7. HTTP-Parser – `HttpParser`

**Dateien:** `include/HttpParser.hpp`, `src/HttpParser.cpp`

`HttpParser` ist eine **inkrementelle Zustandsmaschine**. Sie verarbeitet
HTTP/1.1-Requests häppchenweise, so wie sie über den Socket eintreffen –
auch wenn ein Request über mehrere `recv()`-Aufrufe verteilt ankommt.

### Zustände (`ParseState`)

```
PS_REQUEST_LINE  →  PS_HEADERS  →  PS_BODY_CONTENT_LENGTH  →  PS_COMPLETE
                                →  PS_BODY_CHUNKED          →  PS_COMPLETE
                                →  (kein Body)              →  PS_COMPLETE
                                →  PS_ERROR (bei Fehler)
```

### 7.1 `feed(data, len)` — Bytes einlesen

```cpp
void HttpParser::feed(const char* data, size_t len)
```

Hängt neue Bytes an den internen Puffer `raw_` an und ruft `process()` auf.
Wenn der Parser bereits `PS_COMPLETE` oder `PS_ERROR` ist, wird nichts getan.

---

### 7.2 `process()` — Zustandsmaschine

```cpp
void HttpParser::process()
```

Führt eine `while(true)`-Schleife durch den `switch(state_)` aus:
- Jeder Zustand gibt `true` zurück, wenn er vollständig verarbeitet wurde
  (→ nächster Zustand wird sofort gestartet)
- Gibt `false` zurück, wenn mehr Daten benötigt werden (→ `return`)

---

### 7.3 `parse_request_line()` — Erste Zeile parsen

Liest `"METHOD URI HTTP/VERSION\r\n"`.

- Sucht `\r\n` im Puffer → wartet wenn noch nicht vorhanden
- Validiert die Methode: GET, POST, DELETE, PUT, HEAD, OPTIONS, PATCH
  → sonst `ERR_NOT_IMPLEMENTED` (501)
- Validiert die Version: nur `HTTP/1.0` und `HTTP/1.1`
- URI muss mit `/` beginnen
- Ruft `parse_uri()` auf → füllt `req_.uri.path` und `req_.uri.query`

---

### 7.4 `parse_headers()` — Header-Block parsen

Liest Header-Zeilen bis zur Leerzeile `\r\n\r\n`.

- **Header-Format:** `Key: Value\r\n`
- Keys werden in **Kleinbuchstaben** normalisiert (HTTP ist case-insensitiv)
- **Header-Folding** (RFC 7230 §3.2.6): Zeilen mit führendem Leerzeichen/Tab
  werden an den vorigen Header angehängt
- **Doppelte Header:** Werte werden kommagetrennt kombiniert (RFC 7230 §3.2.2)

Nach den Headern: Entscheidung über den Body:
1. `transfer-encoding: chunked` → `PS_BODY_CHUNKED`
2. `content-length: N` → `bytes_remaining_ = N` → `PS_BODY_CONTENT_LENGTH`
3. Kein Body → `PS_COMPLETE`

---

### 7.5 `parse_body_content_length()` — Body mit bekannter Länge

Liest exakt `content_length` Bytes als Body.
Kann über mehrere `recv()`-Aufrufe verteilt ankommen.

---

### 7.6 `parse_body_chunked()` — Chunked Transfer Encoding

Verarbeitet RFC 7230 §4.1 Chunked Transfer:

```
<hex-size>\r\n
<daten>\r\n
...
0\r\n
\r\n
```

- Liest Chunk-Größe (hexadezimal)
- Überprüft Overflow (Body darf `MAX_BODY_SIZE` nicht überschreiten → 413)
- Hängt Chunk-Daten an `req_.body` an
- Chunk-Größe 0 = Ende → `PS_COMPLETE`

---

### 7.7 URI-Hilfsfunktionen (dateilokal)

| Funktion             | Aufgabe                                              |
|----------------------|------------------------------------------------------|
| `hex_val(c)`         | Hex-Zeichen → Ganzzahl (für Percent-Decoding)        |
| `percent_decode(s)`  | `%2F` → `/`, `%20` → ` `, `+` → ` `                 |
| `parse_query_string` | `"q=hello&page=2"` → `{"q":"hello","page":"2"}`      |
| `parse_uri(raw_uri)` | Teilt URI in `path` und `raw_query` auf              |

---

### 7.8 Fehler-Codes

| `ParseError`         | HTTP-Code | Bedeutung                        |
|----------------------|-----------|----------------------------------|
| `ERR_NONE`           | —         | Kein Fehler                      |
| `ERR_BAD_REQUEST`    | 400       | Ungültige Request-Syntax         |
| `ERR_TOO_LARGE`      | 413       | Body überschreitet `MAX_BODY_SIZE`|
| `ERR_NOT_IMPLEMENTED`| 501       | Unbekannte Methode / HTTP-Version|

---

### 7.9 Wichtige Konstanten

| Konstante        | Wert    | Bedeutung                               |
|------------------|---------|-----------------------------------------|
| `MAX_HEADER_SIZE`| 8192    | Maximale Header-Größe in Bytes          |
| `MAX_BODY_SIZE`  | 1048576 | Maximale Body-Größe (1 MB)              |
| `TIMEOUT_MS`     | 30000   | Verbindungs-Timeout in Millisekunden    |
| `RECV_BUF`       | 4096    | Empfangspuffer-Größe pro `recv()`-Aufruf|

---

## 8. CGI-Handler – `CgiHandler`

**Dateien:** `include/cgi.hpp`, `src/cgi/`

`CgiHandler` ist eine reine **statische Klasse** (kein Konstruktor, keine Instanzen).
Sie startet CGI-Skripte (z.B. Python), kommuniziert mit ihnen über Pipes
und wandelt ihre Ausgabe in eine HTTP-Response um.

### 8.1 `isCgiRequest(fullPath)` — Ist es ein CGI-Request?

```cpp
static bool CgiHandler::isCgiRequest(const std::string& fullPath)
```

Prüft, ob der Dateipfad mit der konfigurierten CGI-Extension endet (z.B. `.py`).
Wird in `respond()` aufgerufen, bevor statische Dateien gesucht werden.

---

### 8.2 `validateCgiFiles(fullpath, client)` — Dateiberechtigungen prüfen

```cpp
static bool CgiHandler::validateCgiFiles(std::string& fullpath, const Client& client)
```

Prüft:
- Interpreter existiert und ist ausführbar (`-x`)
- Skript-Datei hat Leserechte (`-r`) bzw. Ausführungsrechte (`-x`)

*(Implementierung noch in Arbeit)*

---

### 8.3 `startProcess(req, client)` — CGI-Prozess starten

```cpp
static bool CgiHandler::startProcess(const HttpRequest& req, const Client& client)
```

Dies ist die komplexeste Funktion im CGI-Handler.

#### Ablauf

```
startProcess(req, client)
 │
 ├─ 1. Zwei Pipes anlegen:
 │      child_to_parent[2]  → Child schreibt, Parent liest (CGI-Antwort)
 │      parent_to_child[2]  → Parent schreibt, Child liest (POST-Body)
 │
 ├─ 2. fork()
 │
 ├─── Kindprozess (pid == 0):
 │     ├─ dup2(child_to_parent[1], STDOUT_FILENO)  → CGI schreibt auf stdout → Pipe
 │     ├─ dup2(parent_to_child[0], STDIN_FILENO)   → CGI liest stdin von Pipe
 │     ├─ Unnötige Pipe-Enden schließen
 │     ├─ buildEnv(req)     → Umgebungsvariablen als std::map aufbauen
 │     ├─ envMapToChar(env) → char** für execve()
 │     ├─ buildArgv(...)    → argv[0]=interpreter, argv[1]=script
 │     └─ execve(...)       → Prozess ersetzen. Bei Fehler: _exit(127)
 │
 └─── Elternprozess (pid > 0):
       ├─ Unnötige Pipe-Enden schließen
       ├─ set_nonblocking() auf beiden Pipe-Enden
       ├─ POST-Request?
       │    ja: client._state = CGI_WRITING, parent_out = Schreib-Ende
       │   nein: write-Ende sofort schließen → EOF-Signal an Kind
       │          client._state = CGI_READING
       └─ CgiState im Client aktualisieren (pid, parent_in, start_time, is_active)
```

> **Warum `_exit(127)` statt `exit()`?**
> `exit()` würde im Kindprozess die `atexit()`-Handler des Elternprozesses
> ausführen und `stdio`-Puffer leeren — das kann den Elternprozess korrumpieren.
> `_exit()` beendet den Prozess sofort ohne Cleanup.

---

### 8.4 `buildEnv(req)` — CGI-Umgebungsvariablen

```cpp
static std::map<std::string,std::string> CgiHandler::buildEnv(const HttpRequest& req)
```

Baut die Umgebungsvariablen für den CGI-Prozess auf (gemäß RFC 3875):

| Variable             | Wert / Quelle                              |
|----------------------|--------------------------------------------|
| `GATEWAY_INTERFACE`  | `"CGI/1.1"` (fest)                         |
| `SERVER_PROTOCOL`    | `"HTTP/1.1"` (fest)                        |
| `REDIRECT_STATUS`    | `"200"` (für php-cgi benötigt)             |
| `REQUEST_METHOD`     | `req.method` (z.B. `"GET"`)               |
| `QUERY_STRING`       | `req.uri.raw_query` (URL-kodiert!)         |
| `SCRIPT_NAME`        | `req.uri.path`                             |
| `SCRIPT_FILENAME`    | Absoluter Pfad auf Disk (TODO)             |
| `CONTENT_LENGTH`     | Nur bei POST: `req.body.size()`            |
| `CONTENT_TYPE`       | Aus Request-Header, Fallback: `application/octet-stream` |

---

### 8.5 `buildArgv(scriptPath, interpreterPath)` — execve-Argumente

```cpp
char** buildArgv(const std::string& ScriptPath, const std::string& InterpreterPath)
```

Zwei Fälle:

```
Mit Interpreter:   argv = ["/usr/bin/python3", "/var/www/cgi-bin/hello.py", NULL]
Ohne Interpreter:  argv = ["/var/www/cgi-bin/binary.cgi", NULL]
```

---

### 8.6 `envMapToChar(envMap)` — Map → char**

```cpp
char** envMapToChar(const std::map<std::string,std::string>& envMap)
```

Wandelt die `std::map` in ein `char**`-Array der Form `"KEY=VALUE"` um.
Das Array ist `NULL`-terminiert (Anforderung von `execve()`).

> **Hinweis:** Der Speicher wird im Kindprozess mit `new` alloziert,
> aber **nicht** explizit freigegeben, da der Kindprozess nach `execve()`
> oder `_exit()` sofort endet. Das Betriebssystem gibt den Speicher frei.

---

### 8.7 CGI-Output-Parsing (`src/cgi/cgi_output_parsing.cpp`)

Verarbeitet die rohe Ausgabe des CGI-Skripts und wandelt sie in eine
`CgiResponse`-Struktur (intern) um, die dann zu einer `HttpResponse` wird.

| Funktion               | Aufgabe                                              |
|------------------------|------------------------------------------------------|
| `readCgiOutput(fd)`    | Liest alle Bytes vom CGI-Stdout-Pipe                 |
| `parseCgiOutput(raw)`  | Teilt in Header-Block und Body auf                   |
| `parseHeaderBlock`     | Parst CGI-Header (`Status:`, `Content-Type:`, ...)  |
| `isValidStatus`        | Prüft `Status: 200 OK` Format                        |
| `isValidContentType`   | Validiert `Content-Type`-Header                      |
| `isValidKey`           | Prüft Header-Key auf Gültigkeit                      |
| `CgiToHttpResponse`    | Wandelt `CgiResponse` in `HttpResponse` um           |

---

## 9. Gesamtablauf als Sequenzdiagramm

```
Browser          main()      Server         HttpParser     ConfigParser    CgiHandler
   │               │            │               │               │               │
   │               │─parse()───►│               │               │               │
   │               │            │               │──tokenize()──►│               │
   │               │            │               │──runParser()─►│               │
   │               │◄──────────►│               │               │               │
   │               │─epollSetup─►│               │               │               │
   │               │─createServer►│              │               │               │
   │               │             │               │               │               │
   │──GET /──────►│             │               │               │               │
   │               │─epollLoop──►│               │               │               │
   │               │             │─acceptClient()│               │               │
   │               │             │─epollLoop────►│               │               │
   │               │             │─handleClient()│               │               │
   │               │             │─recv()────────│               │               │
   │               │             │─feed()────────►               │               │
   │               │             │               │─process()     │               │
   │               │             │               │─parse_request_line()          │
   │               │             │               │─parse_headers()               │
   │               │             │               │─PS_COMPLETE   │               │
   │               │             │─respond()─────│               │               │
   │               │             │─matchServer()─────────────────►               │
   │               │             │─findLocation()────────────────►               │
   │               │             │─isCgiRequest?─────────────────────────────────►
   │               │             │               │               │    startProcess()
   │               │             │               │               │    fork()→execve()
   │◄──HTTP/1.1 200 OK──────────│               │               │               │
```

---

## 10. Konstanten & Definitionen

**Datei:** `include/tempMono.hpp`

| Konstante           | Wert                            | Bedeutung                          |
|---------------------|---------------------------------|------------------------------------|
| `MAX_CLIENT_AMOUNT` | `100`                           | Max. gleichzeitige Verbindungen    |
| `TIMEOUT_SEC`       | `10`                            | Inaktivitäts-Timeout in Sekunden   |
| `TIMEOUT_M_SEC`     | `10000`                         | Timeout in Millisekunden           |
| `TIMEOUT_N_SEC`     | `10000000000L`                  | Timeout in Nanosekunden            |
| `TEST_PORT`         | `9001`                          | Port für interne Tests             |
| `TEST_ADDR`         | `"127.0.0.1"`                   | Adresse für interne Tests          |
| `TEST_FILE`         | `"config/test_htmls/index_test.html"` | Test-HTML-Datei              |
| `TEST_RESPONSE`     | `"HTTP/1.1 200 OK\r\n\r\n"`    | Minimale Test-Response             |
| `CLIENT_BUFFER_SIZE`| `4096`                          | Empfangspuffer pro Client (Bytes)  |

---

## 11. Bekannte Baustellen & TODOs

| Bereich          | Problem / TODO                                                   |
|------------------|------------------------------------------------------------------|
| `Server::respond`| Noch Test-Stub – echtes Routing fehlt komplett                   |
| `main()`         | Nur erster ServerBlock wird gestartet – alle anderen ignoriert   |
| `CgiHandler`     | `validateCgiFiles()` ist leer                                    |
| `CgiHandler`     | `SCRIPT_FILENAME` und `PATH_INFO` in `buildEnv()` sind Platzhalter|
| `Client`         | `ServerBlock`-Referenz im Struct braucht Initialisierung beim Anlegen|
| `cgi.hpp`        | Redefiniert `epoll_data_t` und `epoll_event` – Konflikt mit `sys/epoll.h`|
| Timeout-Sweep    | `check_and_rm_stale()` und `_last_sweep` sind deklariert aber nicht integriert|
| Port 8081        | Zweiter und dritter ServerBlock werden nie gestartet             |
| Response         | Fehlende `Content-Length` / `Connection: close` → curl hängt     |
