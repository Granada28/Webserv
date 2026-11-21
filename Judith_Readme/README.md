### 👥 Rollen- und Aufgabenverteilung

Um euch nicht im Weg zu stehen, solltet ihr das Projekt in drei logische Kernbereiche (Module) aufteilen. Jeder ist "Owner" seines Bereichs, aber alle müssen die Schnittstellen (Interfaces) gemeinsam definieren.

* **Dev 1: "The Config & Architect" (Setup & Konfiguration)**
* **Aufgaben:** Parsen der NGINX-ähnlichen Konfigurationsdatei. Erstellen der Datenstrukturen für Server-Blöcke, Routes/Locations, Fehlerseiten und Limits.
* **Herausforderung:** Die Config-Datei kann sehr komplex sein. Die Validierung der Eingaben muss kugelsicher sein.


* **Dev 2: "The Networker" (Sockets & Event-Loop)**
* **Aufgaben:** Socket-Erstellung (bind, listen, accept). Aufbau der Haupt-Schleife mit dem Multiplexer (`select`, `poll`, `epoll` oder `kqueue`). Verwaltung von Client-Verbindungen (Timeouts, Disconnects).
* **Herausforderung:** Alles **muss** non-blocking sein (`fcntl` mit `O_NONBLOCK`). Ein blockierender Read/Write-Call bringt den ganzen Server zum Stehen.


* **Dev 3: "The HTTP & CGI Master" (Protokoll & Ausführung)**
* **Aufgaben:** Parsen des rohen HTTP-Requests (Header, Body, Chunked Transfer). Generieren der HTTP-Responses (Status Codes, MIME-Types). Implementierung von GET, POST, DELETE. CGI-Ausführung (via `fork`, `execve` und Pipes).
* **Herausforderung:** CGI-Skripte non-blocking auszuführen und die Pipes korrekt zu lesen, ohne dass der Hauptprozess wartet.



---

### 📅 Projektphasen & Meilensteine

Gehen wir von einer realistischen Bearbeitungszeit von ca. **4 bis 6 Wochen** aus, wenn alle in Vollzeit (oder nahe dran) arbeiten.

| Phase | Dauer | Fokus | Meilenstein (Ziel) |
| --- | --- | --- | --- |
| **1. Research & Design** | Woche 1 | RFCs lesen, Architektur planen, Klassen-Struktur auf dem Whiteboard entwerfen. | Alle verstehen das HTTP/1.1 Protokoll und wissen, wie Sockets/Multiplexing funktionieren. |
| **2. Core & Skeleton** | Woche 2 | Dev 1 baut den Parser; Dev 2 baut den Echo-Server mit Multiplexing; Dev 3 baut Basis-HTTP-Klassen. | Der Server läuft, akzeptiert mehrere Telnet-Verbindungen gleichzeitig und stürzt nicht ab. Config-Daten sind geladen. |
| **3. Integration** | Woche 3 | Config, Sockets und HTTP-Parser zusammenführen. Der Event-Loop reicht eintreffende Strings an den Parser weiter. | Der Browser kann eine statische HTML-Seite vom Server anfordern (GET-Request funktioniert). |
| **4. Features & CGI** | Woche 4 | Chunked Requests (POST), Datei-Uploads, Directory Listing, Fehlerseiten. Dev 3 integriert CGI. | Der Server kann PHP/Python Skripte über CGI ausführen und Ergebnisse an den Browser senden. |
| **5. Stresstest & Fixes** | Woche 5 | `siege` (Stresstest), Memory-Leak-Suche (Valgrind/Leaks), Refactoring. | Der Server überlebt hunderte parallele Requests ohne Absturz oder Memory Leaks. |

---

### ⚠️ Wichtige Tipps für die 42-Evaluation

1. **Non-Blocking ist Gesetz:** Stellt sicher, dass ihr niemals `read()`, `write()`, `recv()` oder `send()` aufruft, ohne vorher durch euren Multiplexer (z.B. `select`) geprüft zu haben, ob der File Descriptor wirklich bereit ist.
2. **Die Schnittstelle (Das Client-Objekt):** Ihr braucht eine zentrale Klasse (z.B. `Client` oder `Connection`), in der der Netzwerk-Status (Dev 2), der geparste Request (Dev 3) und die angewendete Konfiguration (Dev 1) gespeichert werden. Setzt euch am ersten Tag zusammen und definiert genau, wie diese Klasse aussieht!
3. **CGI und Pipes:** Auch Pipes für das CGI-Skript müssen im Multiplexer überwacht werden. Lasst den Hauptprozess niemals per `waitpid()` auf das CGI-Skript warten (außer mit `WNOHANG`), sonst ist euer Server blockiert.
4. **C++98 Restriktionen:** Erinnert euch gegenseitig daran. Keine C++11 Features (wie `auto`, Smart Pointers oder Range-based for-loops).

---

Ein starkes Fundament in der Architektur spart euch am Ende Wochen an Fehlersuche.

Welchen Multiplexer (`select`, `poll`, `epoll` oder `kqueue`) plant ihr für den Kern eures Servers zu verwenden?
