# Webserv — Status & Was fehlt

> Referenz: Commit `b3bb993` (Branch `max_working`) — **20. September 2026**
>
> ⚠️ **Das Projekt kompiliert im aktuellen Stand NICHT.** Die Kompilierungsfehler sind in Abschnitt 1 dokumentiert.

---

## Legende

| Symbol | Bedeutung |
|:------:|-----------|
| ✅ | Fertig und funktional |
| 🔶 | Teilweise implementiert / enthält Bugs |
| ❌ | Fehlt komplett |
| 🚫 | Kompiliert nicht (Syntax-/Logikfehler) |

---

## 1. Kompilierungsfehler (Blocker)

Der Code scheitert aktuell bei `make re`. Folgende Fehler müssen zuerst behoben werden:

### Client.hpp (Zeile 69–70)

```cpp
HttpResponse    HttpResponse;       // ← Member-Name = Type-Name → Compiler-Fehler
const ServerBlock&  ServerBlock;    // ← ServerBlock ist nicht inkludiert + Reference-Member
```

**Fixes:**
- Member umbenennen (z.B. `response` statt `HttpResponse`)
- `#include "ConfigParser.hpp"` hinzufügen
- `const ServerBlock&` → `const ServerBlock*` (Referenz-Member brauchen Konstruktor-Init)

### main.cpp (Zeile 64)

```cpp
Server server(server_address, config);  // ← Server hat keinen 2-Argument-Konstruktor
```

**Fix:** Entweder `config` entfernen oder `Server`-Konstruktor erweitern, der ConfigParser akzeptiert.

### cgi.hpp

| Zeile | Fehler |
|-------|--------|
| 25 | `#include "Judith_ConfigParsing_Idee.hpp"` — Datei enthält Freitext, kein C++ |
| 28–33 | `struct HttpResponse` — Redefinition (bereits in `HttpParser.hpp` definiert) |
| 35–45 | `epoll_data`, `epoll_event` — Redefinition (bereits in `<sys/epoll.h>`) |
| 74 | `static char** env   envMapToChar(...)` — Syntaxfehler (doppelter Identifier) |

### cgi_child_helper.cpp

| Zeile | Fehler |
|-------|--------|
| 7 | `new argv*[3]` → sollte `new char*[3]` sein |
| 10, 15–16 | `scriptPath`/`interpreterPath` → Parameter heißen `ScriptPath`/`InterpreterPath` |
| 82 | `std::to_string()` → nicht verfügbar in C++98 (Makefile: `-std=c++98`) |
| 86–87 | `req.content_type` → Feld existiert nicht in `HttpRequest` |

### cgi_read_write.cpp

| Zeile | Fehler |
|-------|--------|
| 16 | `handleCgiWrite()` — nicht in `cgi.hpp` deklariert |
| 38 | `/*` innerhalb eines Kommentars → Warnung als Fehler |
| 76 | `handleCgiRead()` — nicht in `cgi.hpp` deklariert |
| 83 | `client.pipe_` → Member existiert nicht in `Client` |
| 89 | `return output` in `void`-Funktion |

### Server.cpp

| Zeile | Fehler |
|-------|--------|
| 147–200 | Erste `respond()` (Judith WIP): Pseudocode, nicht kompilierbarer Freitext |
| 204–239 | Zweite `respond()` (Timo): Doppelte Definition derselben Funktion |
| 150 | `cli.ServerBlock` → Member heißt `ServerBlock` = Type-Collision |
| 152 | `uri_` — nicht deklariert |
| 160 | `root(from config file)` — Freitext statt Code |
| 171 | `cli.parser.req_` — privates Member |
| 182–187 | `cli->cgi` → `cli` ist Referenz, nicht Pointer |
| 184, 187 | `addToEpoll()` — Funktion existiert nicht |

### Judith_ConfigParsing_Idee.hpp

Enthält Freitext-Notizen und alte Struct-Redefinitionen (`ServerBlock`, `LocationBlock`). Wird von `cgi.hpp` inkludiert und bricht alles.

---

## 2. Config-Parsing

| Feature | Status | Datei |
|---------|:------:|-------|
| Tokenizer (Lexer) | ✅ | `ConfigParser.cpp` |
| `server {}` Block parsen | ✅ | `ConfigParser.cpp` |
| `location {}` Block parsen | ✅ | `ConfigParser.cpp` |
| `matchServer()` — Virtual Host Lookup | ✅ | `ConfigParser.cpp` |
| `findLocation()` — Longest Prefix Match | ✅ | `ConfigParser.cpp` |
| Fehlervalidierung | ✅ | `ConfigParser.cpp` |
| ConfigParser-Tests | ✅ | `test_configparser.sh` |

**→ Vollständig implementiert.** Der einzige fertige Bereich.

---

## 3. HTTP-Parsing

| Feature | Status | Datei |
|---------|:------:|-------|
| Request-Line parsen (Method, URI, Version) | ✅ | `HttpParser.cpp` |
| URI parsen (Path + Query + Percent-Decoding) | ✅ | `HttpParser.cpp` |
| Header parsen (case-insensitive, Folding) | ✅ | `HttpParser.cpp` |
| Body: Content-Length | ✅ | `HttpParser.cpp` |
| Body: Chunked Transfer-Encoding | ✅ | `HttpParser.cpp` |
| Max-Header-Size Check (8192 Bytes) | ✅ | `HttpParser.hpp` |
| Body-Size Limit aus Config nutzen | ❌ | — |
| Parser-Reset für Keep-Alive | ❌ | — |

**→ Fast vollständig.** Body-Limit ist hardcoded (1MB), nicht aus Config.

---

## 4. Networking / Event-Loop

| Feature | Status | Datei |
|---------|:------:|-------|
| Socket erstellen (socket/bind/listen) | ✅ | `Server.cpp` |
| epoll Event-Loop (create/wait) | ✅ | `Server.cpp` |
| Client accept (non-blocking) | ✅ | `Server.cpp` |
| Client-Map (fd → Client) | ✅ | `Server.cpp` |
| recv() + Parser-Feed | ✅ | `Server.cpp` |
| Mehrere Ports/Server-Blöcke starten | ❌ | `main.cpp` |
| Config an Server übergeben | ❌ | `Server.hpp` |
| `addToEpoll()` Helper | ❌ | `Server.cpp` |
| EPOLLOUT für non-blocking send | ❌ | — |
| `remove_all_clients()` | ❌ | deklariert, nicht implementiert |
| `check_and_rm_stale()` — Timeout | ❌ | deklariert, nicht implementiert |
| `connectClient()` | ❌ | deklariert, nicht implementiert |
| Graceful Shutdown (alle FDs schließen) | ❌ | — |
| Copy/Move Konstruktoren (Rule of Three) | ❌ | `Server.hpp` |

**Aktueller Zustand:** main.cpp startet nur den **ersten** Server-Block. Server hat keinen Zugriff auf ConfigParser.

---

## 5. HTTP-Routing & Response (der fehlende Kern)

> **Nichts davon existiert.** Die `respond()`-Funktion sendet eine hardcoded `"HTTP/1.1 200 OK\r\n\r\n"` + den Inhalt einer Testdatei. Es gibt zwei kollidierennde Versionen von `respond()` im Code.

| Feature | Status |
|---------|:------:|
| Request → ServerBlock zuordnen (via `matchServer()`) | ❌ |
| Request → LocationBlock zuordnen (via `findLocation()`) | ❌ |
| Methoden-Check → 405 Method Not Allowed | ❌ |
| Filepath auflösen (root + URI-Path) | ❌ |
| Statische Datei ausliefern (File lesen → Response senden) | ❌ |
| Content-Type Detection (MIME-Types) | ❌ |
| Directory Listing (autoindex on/off) | ❌ |
| Index-Datei Lookup (index.html) | ❌ |
| HTTP Redirect (return 301/302) | ❌ |
| Custom Error Pages (error_page 404 ...) | ❌ |
| Default Error Responses (400, 403, 404, 405, 413, 500, 502) | ❌ |
| Response-Builder (Status-Line + Headers + Body) | ❌ |
| `client_max_body_size` Enforcement | ❌ |
| Keep-Alive (Connection: keep-alive) | ❌ |
| File Upload (POST + upload_store) | ❌ |
| DELETE-Methode (Datei löschen) | ❌ |

---

## 6. CGI

| Feature | Status | Datei |
|---------|:------:|-------|
| `isCgiRequest()` — Extension-Check | 🔶 | `cgi_public_functions.cpp` |
| `startProcess()` — fork/pipe/execve | 🔶 | `cgi_public_functions.cpp` |
| `buildEnv()` — CGI Environment | 🚫 | `cgi_child_helper.cpp` |
| `buildArgv()` — exec-Argumente | 🚫 | `cgi_child_helper.cpp` |
| `envMapToChar()` — Map → char** | ✅ | `cgi_child_helper.cpp` |
| `validateCgiFiles()` — Berechtigungsprüfung | ❌ | Stub (leerer Body) |
| `handleCgiWrite()` — Body an Script senden | 🚫 | `cgi_read_write.cpp` |
| `handleCgiRead()` — Script-Output lesen | 🚫 | `cgi_read_write.cpp` |
| CGI Output parsen (Header + Body trennen) | 🔶 | `cgi_output_parsing.cpp` |
| `CgiToHttpResponse()` — CGI → HTTP | 🔶 | `cgi_read_write.cpp` |
| CGI Timeout (504) | ❌ | — |
| CGI Process Cleanup (`waitpid()`) | ❌ | — |
| Epoll-Integration für CGI-Pipes | ❌ | — |
| cgi_ext/cgi_pass aus Config nutzen | ❌ | Hardcoded `.py` |

**Zusammenfassung:** Das CGI-Gerüst (fork/pipe/execve-Logik) hat die richtige Architektur, ist aber:
1. Nicht kompilierbar (Syntax-/Logikfehler)
2. Nie aufgerufen (kein Routing vorhanden)
3. Nicht in die epoll-Loop integriert

---

## 7. Dead Code & Aufräumen

| Datei | Problem |
|-------|---------|
| `Judith_ConfigParsing_Idee.hpp` | Freitext-Notizen, kein C++. Wird inkludiert und bricht den Build |
| `StateMachine.hpp` | Leere Struct + leere Klasse, nirgends genutzt |
| `oldServ.cpp` | Alte Server-Version in `src/`, wird nicht kompiliert |
| `tempMono.hpp` | Hardcoded `TEST_PORT 9001`, `TEST_FILE`, `TEST_RESPONSE` |
| `Server.cpp` Zeile 145–200 | Judith's WIP respond() — Pseudocode/Freitext im Quellcode |
| `Client.hpp` Zeile 73–84 | Auskommentierte alte Class-Version |
| `src/Server.o`, `src/main.o` | Object-Files im Source-Verzeichnis |

---

## 8. Aufgabenverteilung (Vorschlag)

### 🔴 Sofort (Projekt kompiliert nicht)

| # | Aufgabe | Wer | Geschätzte Dauer |
|---|---------|-----|-----------------|
| 1 | Kompilierungsfehler fixen (siehe Abschnitt 1) | Alle | 1–2 Stunden |
| 2 | Dead Code entfernen + aufräumen | Alle | 30 Min |

### 🟠 Kern-Features (ohne diese kein funktionierender Webserver)

| # | Aufgabe | Abhängigkeiten |
|---|---------|----------------|
| 3 | **Response-Builder** — HTTP-Response zusammenbauen | — |
| 4 | **Routing** — Request → ServerBlock → LocationBlock | Config an Server übergeben |
| 5 | **Statische Dateien ausliefern** — File → Response | Routing, Response-Builder |
| 6 | **Error Responses** — 400, 404, 405, 500 etc. | Response-Builder |
| 7 | **Config an Server weitergeben** | — |
| 8 | **Mehrere Ports** starten | #7 |

### 🟡 Subject-Anforderungen

| # | Aufgabe | Abhängigkeiten |
|---|---------|----------------|
| 9 | **CGI komplett durchverbinden** | Routing, Epoll-Integration |
| 10 | **Directory Listing** (autoindex) | Routing |
| 11 | **Redirects** (return 301/302) | Routing |
| 12 | **DELETE-Methode** | Routing |
| 13 | **File Upload** (POST + upload_store) | Routing |
| 14 | **Client Timeout / Stale Connection Sweep** | — |
| 15 | **Keep-Alive** + Parser-Reset | — |
| 16 | **Custom Error Pages** aus Config | Error Responses |
| 17 | **client_max_body_size** aus Config enforced | Routing |

---

## 9. Datei-Übersicht (Commit b3bb993)

```
include/
├── Client.hpp                        🚫  Kompiliert nicht (Zeile 69–70)
├── ConfigParser.hpp                  ✅  Vollständig
├── HttpParser.hpp                    ✅  Vollständig
├── Server.hpp                        🔶  3 Methoden deklariert, nicht implementiert
├── cgi.hpp                           🚫  Redefinitionen, Syntaxfehler, falscher Include
├── tempMono.hpp                      🔶  Hardcoded Test-Werte
├── StateMachine.hpp                  ❌  Leer
└── Judith_ConfigParsing_Idee.hpp     🚫  Notizen/Freitext (bricht den Build)

src/
├── main.cpp                          🚫  Server(addr, config) — kein 2-Arg-Konstruktor
├── ConfigParser.cpp                  ✅  530 Zeilen, vollständig
├── HttpParser.cpp                    ✅  427 Zeilen, vollständig
├── Server.cpp                        🚫  Doppeltes respond(), Pseudocode, undefinierte Vars
├── oldServ.cpp                       ❌  Dead Code
└── cgi/
    ├── cgi_child_helper.cpp          🚫  Typfehler, falsche Variablennamen, C++11-Code
    ├── cgi_public_functions.cpp      🔶  startProcess Gerüst, kompiliert nach Fix
    ├── cgi_read_write.cpp            🚫  Nicht deklarierte Methoden, return in void
    └── cgi_output_parsing.cpp        🔶  Parsing-Logik vorhanden, nie aufgerufen
```

---

## 10. Zusammenfassung

| Bereich | Fortschritt |
|---------|-------------|
| Config-Parsing | ██████████ 100% |
| HTTP-Parsing | █████████░ 90% |
| Networking / epoll | ██████░░░░ 60% |
| Routing & Response | ░░░░░░░░░░ 0% |
| CGI | ███░░░░░░░ 30% |
| Kompilierbarkeit | ░░░░░░░░░░ **BROKEN** |

**Nächster Schritt:** Kompilierungsfehler fixen → dann Routing + Response-Builder implementieren.
