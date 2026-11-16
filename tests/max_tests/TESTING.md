# Webserv — Test-Dokumentation

Alle Kommandos zum Bauen, Starten und Testen des Webservers.

---

## 1. Bauen

```bash
make          # Kompilieren
make re       # Clean + Kompilieren
make clean    # Objektdateien löschen
make fclean   # Alles löschen (Binary + Objekte)
```

---

## 2. Server starten

```bash
# Standard-Start (config/default.conf hat 3 Server-Blöcke: 8080, 8081, 8080)
./webserv config/default.conf

# Erwartete Ausgabe:
#   Config loaded: 3 server block(s).
#   Server listening on 127.0.0.1:8080
```

### Port belegt? (»Bind went wrong«)
Falls der Port noch von einem alten Prozess belegt ist:

```bash
# Prozess auf Port 8080 finden und killen
fuser -k 8080/tcp

# Dann erneut starten
./webserv config/default.conf
```

### Server mit Valgrind starten (Memory Leak Check)

```bash
valgrind --leak-check=full --track-fds=yes ./webserv config/default.conf
```

### Server beenden

```
Ctrl+C   (SIGINT — Server fährt sauber herunter)
```

---

## 3. HTTP-Requests testen (curl)

> **Hinweis:** Der Server muss laufen, bevor curl-Kommandos ausgeführt werden.

### 3.1 Einfacher GET-Request

```bash
# Minimal
curl http://127.0.0.1:8080/

# Verbose (zeigt Request + Response Header)
curl -v http://127.0.0.1:8080/
```

### 3.2 GET mit spezifischem Pfad

```bash
curl -v http://127.0.0.1:8080/index.html
curl -v http://127.0.0.1:8080/files/
curl -v http://127.0.0.1:8080/nonexistent   # → sollte 404 geben
```

### 3.3 POST-Request (mit Body)

```bash
# Einfacher POST mit Text-Body
curl -v -X POST -d "name=Max&age=25" http://127.0.0.1:8080/

# POST mit JSON-Body
curl -v -X POST \
  -H "Content-Type: application/json" \
  -d '{"key": "value"}' \
  http://127.0.0.1:8080/
```

### 3.4 DELETE-Request

```bash
curl -v -X DELETE http://127.0.0.1:8080/upload/testfile.txt
```

### 3.5 File-Upload (POST mit Datei)

```bash
# Datei hochladen (location /upload in config)
curl -v -X POST -F "file=@/tmp/testfile.txt" http://127.0.0.1:8080/upload
```

### 3.6 CGI testen (Python-Skript)

```bash
# GET-Request an CGI-Endpunkt
curl -v http://127.0.0.1:8080/cgi-bin/script.py

# POST-Request an CGI mit Body
curl -v -X POST \
  -d "input=hello" \
  http://127.0.0.1:8080/cgi-bin/script.py

# CGI mit Query-String
curl -v "http://127.0.0.1:8080/cgi-bin/script.py?name=Max&action=test"
```

### 3.7 Redirect testen

```bash
# 301 Redirect (location /old → /)
curl -v http://127.0.0.1:8080/old

# 302 Redirect (location /github → https://github.com)
curl -v http://127.0.0.1:8080/github

# Redirect automatisch folgen
curl -v -L http://127.0.0.1:8080/old
```

### 3.8 Virtual Hosts testen (Host-Header)

```bash
# Request an den primären Server-Block (localhost)
curl -v -H "Host: localhost" http://127.0.0.1:8080/

# Request an den Test-Server-Block (test.local)
curl -v -H "Host: test.local" http://127.0.0.1:8080/

# Zweiter Server-Block auf Port 8081
curl -v http://127.0.0.1:8081/
```

### 3.9 Großen Body senden (client_max_body_size testen)

```bash
# 11 MB Body → sollte 413 (Too Large) geben bei 10M Limit
dd if=/dev/zero bs=1M count=11 2>/dev/null | curl -v -X POST --data-binary @- http://127.0.0.1:8080/

# 512 KB Body → sollte akzeptiert werden
dd if=/dev/zero bs=1K count=512 2>/dev/null | curl -v -X POST --data-binary @- http://127.0.0.1:8080/
```

### 3.10 Nicht erlaubte Methode testen

```bash
# POST auf / (nur GET erlaubt) → sollte 405 geben
curl -v -X POST http://127.0.0.1:8080/

# DELETE auf / → sollte 405 geben
curl -v -X DELETE http://127.0.0.1:8080/
```

### 3.11 Fehlerhafte Requests

```bash
# Manueller fehlerhafter HTTP-Request (bad request line)
echo -e "INVALID REQUEST\r\n\r\n" | nc 127.0.0.1 8080

# Leerer Request
echo -e "\r\n\r\n" | nc 127.0.0.1 8080

# Zu langer Header
python3 -c "print('GET / HTTP/1.1\r\nHost: localhost\r\nX-Long: ' + 'A'*9000 + '\r\n\r\n')" | nc 127.0.0.1 8080
```

---

## 4. Lasttests

### 4.1 Parallele Requests mit curl

```bash
# 64 parallele Requests gleichzeitig
curl --parallel --parallel-immediate --parallel-max 64 \
  http://127.0.0.1:8080/ http://127.0.0.1:8080/ \
  http://127.0.0.1:8080/ http://127.0.0.1:8080/ \
  http://127.0.0.1:8080/ http://127.0.0.1:8080/ \
  http://127.0.0.1:8080/ http://127.0.0.1:8080/ \
  http://127.0.0.1:8080/ http://127.0.0.1:8080/
```

### 4.2 Viele Requests hintereinander (Stress-Test)

```bash
# 100 sequentielle Requests
for i in $(seq 1 100); do
  curl -s -o /dev/null -w "Request $i: HTTP %{http_code}\n" http://127.0.0.1:8080/
done
```

### 4.3 Siege (HTTP Load Testing Tool)

```bash
# Installation
sudo apt install siege

# 50 gleichzeitige Nutzer, 10 Sekunden lang
siege -c 50 -t 10S http://127.0.0.1:8080/

# 100 gleichzeitige Nutzer, 30 Sekunden, Benchmark-Modus
siege -b -c 100 -t 30S http://127.0.0.1:8080/
```

### 4.4 Python Stress-Test (existierendes Skript)

```bash
python3 tests/timo_tests/simple_test.py
```

---

## 5. Automatisierte Tests

### 5.1 ConfigParser-Tests

Testet ob der Parser gültige Configs akzeptiert und ungültige ablehnt:

```bash
bash tests/max_tests/test_configparser.sh
```

Getestete Szenarien:
- **Gültige Configs:** minimaler Server-Block, Host:Port Format, `server_name`, mehrere Blöcke, `error_page`, `client_max_body_size` (K/M/G), `location` mit allen Direktiven, Kommentare, `return` Redirects
- **Ungültige Configs:** fehlende `listen`-Direktive, Port out-of-range, ungültige HTTP-Methoden (PATCH/PUT), fehlende schließende Klammer, unbekannte Direktiven, doppelte `listen`

---

## 6. Verbindungstests mit netcat

```bash
# Manuellen HTTP-Request senden (niedrig-level)
echo -e "GET / HTTP/1.1\r\nHost: localhost\r\n\r\n" | nc 127.0.0.1 8080

# Keep-Alive testen (zwei Requests über eine Verbindung)
(echo -e "GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n"; \
 sleep 1; \
 echo -e "GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n") | nc 127.0.0.1 8080

# Langsamen Client simulieren (Timeout testen)
(echo -e "GET / HTTP/1.1\r\nHost: localhost\r\n"; sleep 15; echo -e "\r\n") | nc 127.0.0.1 8080
```

---

## 7. Browser-Test

Server starten und im Browser öffnen:

```
http://127.0.0.1:8080/
http://127.0.0.1:8081/
```

Browser DevTools (F12) → Network-Tab zeigt alle Request/Response Details.

---

## 8. Konfigurations-Referenz (default.conf)

| Server-Block | Port | Host           | server_name              |
|:---:|:---:|:---:|:---:|
| VHost 1      | 8080 | 127.0.0.1      | localhost, webserv.local  |
| VHost 2      | 8081 | 0.0.0.0        | secondary.local           |
| VHost 3      | 8080 | 0.0.0.0        | test.local                |

### Locations (VHost 1)

| Pfad        | Methoden       | Beschreibung                    |
|:---:|:---:|:---:|
| `/`         | GET            | Hauptseite, `index.html`        |
| `/files`    | GET            | Directory Listing (autoindex)   |
| `/upload`   | POST, DELETE   | Datei-Upload, max 50M           |
| `/cgi-bin`  | GET, POST      | Python CGI-Skripte              |
| `/old`      | —              | 301 Redirect → `/`              |
| `/github`   | —              | 302 Redirect → github.com       |

---

## 9. Schnell-Referenz

```bash
# Build + Start
make re && ./webserv config/default.conf

# In zweitem Terminal testen
curl -v http://127.0.0.1:8080/

# ConfigParser-Tests laufen lassen
bash tests/max_tests/test_configparser.sh

# Port freigeben falls belegt
fuser -k 8080/tcp
```
