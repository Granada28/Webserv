# Webserv — Was fehlt noch?

Status-Übersicht basierend auf dem aktuellen Commit (`755c58f` — Branch `max_working`).

---

## Legende

| Symbol | Bedeutung |
|:------:|-----------|
| ✅ | Fertig und funktional |
| 🔶 | Teilweise implementiert / Stub vorhanden |
| ❌ | Fehlt komplett |

---

## 1. Config-Parsing

| Feature | Status | Datei | Anmerkung |
|---------|:------:|-------|-----------|
| Tokenizer (Lexer) | ✅ | `ConfigParser.cpp` | Vollständig |
| `server {}` Block parsen | ✅ | `ConfigParser.cpp` | `listen`, `server_name`, `root`, `error_page`, `client_max_body_size` |
| `location {}` Block parsen | ✅ | `ConfigParser.cpp` | `allowed_methods`, `root`, `index`, `autoindex`, `upload_store`, `cgi_pass`, `cgi_ext`, `return`, `client_max_body_size` |
| `matchServer()` (Virtual Hosts) | ✅ | `ConfigParser.cpp` | Lookup per Host + Port |
| `findLocation()` (Longest Prefix) | ✅ | `ConfigParser.cpp` | Longest-prefix match |
| Fehlervalidierung | ✅ | `ConfigParser.cpp` | Port-Range, doppeltes listen, unbekannte Methoden, etc. |
| ConfigParser-Tests | ✅ | `test_configparser.sh` | 30+ Testfälle |

---

## 2. HTTP-Parsing

| Feature | Status | Datei | Anmerkung |
|---------|:------:|-------|-----------|
| Request-Line parsen | ✅ | `HttpParser.cpp` | Method, URI, Version |
| URI parsen (Path + Query) | ✅ | `HttpParser.cpp` | Percent-Decoding, Query-String Map |
| Header parsen | ✅ | `HttpParser.cpp` | Case-insensitive, Header-Folding, Duplicate-Merge |
| Body: Content-Length | ✅ | `HttpParser.cpp` | Streaming über mehrere recv()-Aufrufe |
| Body: Chunked Transfer | ✅ | `HttpParser.cpp` | Chunk-Parsing mit Hex-Size |
| Max-Header-Size Check | ✅ | `HttpParser.hpp` | 8192 Bytes |
| Max-Body-Size Check | 🔶 | `HttpParser.hpp` | Hardcoded 1MB — nutzt **NICHT** die Config `client_max_body_size` |
| Parser Reset nach Request | ❌ | — | Parser kann nicht für Keep-Alive wiederverwendet werden |

---

## 3. Networking / Event-Loop

| Feature | Status | Datei | Anmerkung |
|---------|:------:|-------|-----------|
| Socket erstellen (socket/bind/listen) | ✅ | `Server.cpp` | Non-blocking, `SO_REUSEADDR` |
| epoll Event-Loop | ✅ | `Server.cpp` | `epoll_create1`, `epoll_wait` |
| Client accept (non-blocking) | ✅ | `Server.cpp` | `accept()` + `fcntl(O_NONBLOCK)` |
| Client-Map (fd → Client) | ✅ | `Server.cpp` | `std::map<int, Client>` |
| recv() + Parser-Feed | ✅ | `Server.cpp` | `handleClient()` empfängt Daten, füttert Parser |
| **Mehrere Ports/Server-Blöcke** | ❌ | `main.cpp:54` | Nur der **erste** Server-Block wird gestartet. Config hat 3 Blöcke (8080, 8081, 8080) — alle weiteren werden ignoriert |
| **Config an Server übergeben** | ❌ | `Server.hpp` | Server hat keinen Zugriff auf `ConfigParser`. Braucht Referenz für Routing |
| **Epoll: CGI-Pipe-FDs registrieren** | ❌ | `Server.cpp` | `addToEpoll()` fehlt. CGI-Pipes können nicht ins epoll eingehängt werden |
| **Epoll: EPOLLOUT für Response-Senden** | ❌ | `Server.cpp` | Aktuell wird direkt `send()` aufgerufen (blockierend). Sollte non-blocking mit EPOLLOUT sein |
| **Client Timeout-Sweep** | ❌ | `Server.cpp` | `check_and_rm_stale()` ist deklariert aber nicht implementiert. `_last_sweep` wird nie gesetzt |
| **remove_all_clients()** | ❌ | `Server.hpp:35` | Deklariert, nicht implementiert |
| **Graceful Shutdown** | 🔶 | `main.cpp` | `SIGINT` stoppt die Loop, aber offene Clients/FDs werden nicht sauber geschlossen |
| **Copy/Move Konstruktoren** | ❌ | `Server.hpp:24` | Kommentar sagt „make copy/copy-assignment" — fehlt (Rule of Three) |

---

## 4. HTTP-Routing & Response-Building

> **Das ist der größte fehlende Block.** Aktuell gibt es kein Routing — der Server schickt immer dieselbe hardcoded Test-Response.

| Feature | Status | Datei | Anmerkung |
|---------|:------:|-------|-----------|
| **Request → ServerBlock zuordnen** | ❌ | — | `matchServer()` existiert im ConfigParser, wird aber nie aufgerufen |
| **Request → LocationBlock zuordnen** | ❌ | — | `findLocation()` existiert, wird nie aufgerufen |
| **Methoden-Check (405)** | ❌ | — | `allowed_methods` aus Config wird nie geprüft |
| **Filepath-Auflösung (root + URI)** | ❌ | — | Kein Code, der `root` + Request-Path zum Dateipfad zusammensetzt |
| **Statische Dateien ausliefern** | ❌ | — | Kein Code für File-Read → Response. Aktuell wird eine hardcoded `TEST_FILE` gesendet |
| **Content-Type Detection** | ❌ | — | Kein MIME-Type Lookup (z.B. `.html` → `text/html`) |
| **Directory Listing (autoindex)** | ❌ | — | `autoindex on` wird geparst aber nie verarbeitet |
| **Index-Datei Lookup** | ❌ | — | `index index.html` wird geparst aber nie verarbeitet |
| **HTTP Redirect (return 301/302)** | ❌ | — | Redirect-Direktiven werden geparst aber nie ausgeführt |
| **Error Pages (error_page)** | ❌ | — | Custom Error-Pages aus Config werden nie geladen |
| **Response-Builder** | ❌ | — | Kein Code, der einen vollständigen HTTP-Response zusammenbaut (Status-Line + Headers + Body) |
| **client_max_body_size Enforcement** | ❌ | — | Config-Wert wird geparst, aber HttpParser nutzt nur sein eigenes Hardcoded-Limit |
| **Keep-Alive / Connection-Management** | ❌ | — | `keep_alive` Field existiert in Client, wird nie gesetzt. Parser wird nicht resetted |
| **File Upload (POST + upload_store)** | ❌ | — | `upload_store` wird geparst, Upload-Handling fehlt komplett |
| **DELETE-Methode** | ❌ | — | Kein Code, der Dateien löscht |

---

## 5. CGI

| Feature | Status | Datei | Anmerkung |
|---------|:------:|-------|-----------|
| `isCgiRequest()` — Extension-Check | ✅ | `cgi_public_functions.cpp` | Nur `.py` — sollte `cgi_ext` aus Config nutzen |
| `startProcess()` — fork/pipe/execve | 🔶 | `cgi_public_functions.cpp` | Grundgerüst steht, aber nutzt `const_cast` Hack. `startProcess()` wird aktuell **nie aufgerufen** |
| `buildEnv()` — CGI Environment | 🔶 | `cgi_child_helper.cpp` | Grundlegende Vars gesetzt. `SCRIPT_FILENAME` und `PATH_INFO` haben Platzhalter-Werte `"x"` |
| `buildArgv()` — exec-Argumente | ✅ | `cgi_child_helper.cpp` | |
| `envMapToChar()` — Map → char** | ✅ | `cgi_child_helper.cpp` | |
| `validateCgiFiles()` — Dateiberechtigungen | ❌ | `cgi_public_functions.cpp` | Stub — gibt immer `true` zurück |
| **`handleCgiWrite()` — Body an Script senden** | ❌ | `cgi_read_write.cpp` | Stub — leerer Body, `(void)cli` |
| **`handleCgiRead()` — Skript-Output lesen** | 🔶 | `cgi_read_write.cpp` | Liest raw-Bytes, aber parsed/verarbeitet nichts |
| **CGI Output parsen** | 🔶 | `cgi_output_parsing.cpp` | Header-Parsing-Code existiert, wird aber nie aufgerufen |
| **`CgiToHttpResponse()` — CGI → HTTP** | ❌ | `cgi_read_write.cpp` | Stub — gibt immer 200 OK zurück |
| **CGI Timeout (504)** | ❌ | — | `start_time` wird gesetzt, aber nie gegen Timeout geprüft |
| **CGI Process Cleanup** | ❌ | — | Kein `waitpid()` Call im Parent. Zombie-Prozesse möglich |
| **Epoll-Integration für CGI-Pipes** | ❌ | `Server.cpp` | CGI-Pipe FDs werden nicht ins epoll registriert. Kein Dispatch in der Event-Loop |
| **CGI mit cgi_ext aus Config** | ❌ | — | Hardcoded `.py`. Sollte `cgi_ext` und `cgi_pass` aus `LocationBlock` nutzen |

---

## 6. Architektur & Code-Qualität

| Problem | Datei | Anmerkung |
|---------|-------|-----------|
| `Judith_ConfigParsing_Idee.hpp` ist noch im Repo | `include/` | Notizen/Draft-Datei, kein gültiges C++. Wird nicht mehr included, aber sollte entfernt werden |
| `StateMachine.hpp` ist leer | `include/` | Leere Struct + leere Klasse, wird nirgends genutzt |
| `oldServ.cpp` liegt noch in `src/` | `src/` | Alte Server-Version, wird nicht kompiliert aber liegt rum |
| `tempMono.hpp` enthält hardcoded Test-Defines | `include/` | `TEST_PORT 9001`, `TEST_FILE`, `TEST_RESPONSE` — sollten entfernt werden sobald echtes Routing existiert |
| `Server.o` und `main.o` liegen in `src/` | `src/` | Object-Files sollten nur in `obj/` liegen (`.gitignore` prüfen) |
| `cgi.hpp` wird nicht von `Server.cpp` included | `Server.cpp:15` | Auskommentiert weil cgi.hpp Fixes brauchte — ist jetzt gefixt, Include kann wiederhergestellt werden |
| Client hat keinen Konstruktor | `Client.hpp` | Members wie `_client_fd`, `keep_alive`, `_state`, `serverBlock` werden nie initialisiert |
| `Client._state` wird nie gesetzt/abgefragt | `Server.cpp` | State-Machine (`WAITING_FOR_REQUEST`, etc.) existiert im Enum, wird nie genutzt |

---

## 7. Zusammenfassung: Prioritäten

### 🔴 Kritisch (Server funktioniert ohne diese nicht korrekt)

1. **Response-Builder** — HTTP-Responses korrekt zusammenbauen (Status-Line, Headers, Body)
2. **Routing** — Request → ServerBlock → LocationBlock → Filepath auflösen
3. **Statische Dateien ausliefern** — File lesen und als Response senden
4. **Mehrere Ports** — Alle Server-Blöcke starten, nicht nur den ersten
5. **Config an Server übergeben** — Server braucht Zugriff auf ConfigParser für Routing

### 🟡 Wichtig (Subject-Anforderungen)

6. **Error-Pages** — Custom 404, 500, etc. aus Config laden
7. **CGI komplett durchverbinden** — startProcess → epoll → handleRead → parseOutput → Response
8. **Directory Listing** (autoindex)
9. **Redirects** (return 301/302)
10. **DELETE-Methode**
11. **File Upload** (POST + upload_store)
12. **Client Timeout**
13. **Keep-Alive**

### 🟢 Nice-to-have / Cleanup

14. Client Konstruktor mit Default-Werten
15. State-Machine tatsächlich nutzen
16. Draft-/Dead-Code entfernen
17. Rule of Three für Server-Klasse
18. Non-blocking send() mit EPOLLOUT

---

## 8. Datei-Übersicht

```
include/
├── Client.hpp              ✅  Struct definiert, Members nicht initialisiert
├── ConfigParser.hpp        ✅  Vollständig
├── HttpParser.hpp          ✅  Vollständig
├── Server.hpp              🔶  3 Methoden deklariert aber nicht implementiert
├── cgi.hpp                 🔶  Deklarationen ok, viele Stubs
├── tempMono.hpp            🔶  Hardcoded Test-Werte
├── StateMachine.hpp        ❌  Leer
└── Judith_ConfigParsing_Idee.hpp  ❌  Draft/Notizen (kein C++)

src/
├── main.cpp                🔶  Nur 1 Server-Block, Config nicht weitergereicht
├── ConfigParser.cpp        ✅  Vollständig (530 Zeilen)
├── HttpParser.cpp          ✅  Vollständig (427 Zeilen)
├── Server.cpp              🔶  Event-Loop funktioniert, Routing + Response fehlen
├── oldServ.cpp             ❌  Dead Code
└── cgi/
    ├── cgi_child_helper.cpp      🔶  buildArgv/envMapToChar ok, buildEnv Platzhalter
    ├── cgi_public_functions.cpp  🔶  startProcess Gerüst, nie aufgerufen
    ├── cgi_read_write.cpp        ❌  Alles Stubs
    └── cgi_output_parsing.cpp    🔶  Parsing-Logik vorhanden, nie aufgerufen
```
