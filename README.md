*This project has been created as part of the 42 curriculum by jpaselt, tanschpe, maeglin.*

# Webserv

## Description

**Webserv** is a lightweight, non-blocking HTTP/1.1 web server written in **C++98** without external libraries. Inspired by NGINX, its goal is to implement the core mechanics of HTTP server architecture from scratch: socket multiplexing via Linux `epoll`, incremental HTTP request parsing, NGINX-style configuration and route matching, static file serving, file uploads and deletions, directory autoindexing, HTTP redirections, and asynchronous CGI execution.

### Features

- **Single-loop non-blocking I/O**: One `epoll_wait()` event loop (`Server::epollLoop()`) monitors all listening sockets, active client connections, and CGI stdin/stdout pipes simultaneously for both read (`EPOLLIN`) and write (`EPOLLOUT`) readiness.
- **Multi-port & Virtual Hosting**: Listens on multiple `host:port` pairs concurrently and selects matching `server` blocks using the `Host` header (`server_name`).
- **HTTP/1.1 Protocol Support**:
  - Methods: `GET`, `POST`, `DELETE`, `HEAD` (returns `501 Not Implemented` for unsupported methods and `405 Method Not Allowed` with an `Allow` header when disallowed on a route).
  - Persistent connections (`Connection: keep-alive` / `close`) and HTTP pipelining.
  - Incremental `Content-Length` and `Transfer-Encoding: chunked` body parsing (including chunk extensions and split TCP packets).
  - Accurate HTTP status codes and custom `error_page` files with built-in HTML fallback pages when no custom page is configured.
- **Routing & Static Content**:
  - Longest-prefix `location` matching with per-location `root`, `index`, `autoindex` (`on`/`off`), `allowed_methods`, `client_max_body_size`, `upload_store`, and HTTP `return` redirects (`301`/`302`).
  - URI percent-decoding and path normalization to reject path traversal (`/../` -> `400 Bad Request`).
- **Asynchronous Full-Duplex CGI**:
  - Executes CGI scripts in a child process (`fork()` + `chdir()` into script directory + `execve()`) with non-blocking stdin/stdout pipes registered in `epoll`.
  - Streams large request and response payloads (tested up to 100 MB+) without deadlocking or blocking other clients, handles CGI timeouts (`504 Gateway Timeout`) and crashes (`502 Bad Gateway`), and reaps finished child processes without zombies.
- **Bonus Features**:
  - **Cookies & Session Management**: Parses incoming `Cookie` headers into `HttpRequest::cookies`, sets multiple `Set-Cookie` headers via `Response::addCookie()`, forwards CGI `Set-Cookie` headers, and tracks browser visit counts with a live indicator in `www/index.html`.
  - **Multiple CGI Systems**: Supports interpreted CGI scripts (Python `/usr/bin/python3` for `.py`), compiled CGI test binaries (`./cgi_tester` for `.bla`), and directly executable `.cgi` binaries.

---

## Technical Choices & Architecture

| Component                     | Files                                                                                                                     | Responsibility                                                                                                                                                           |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| **Entrypoint**          | `src/main.cpp`                                                                                                          | Parses CLI config path (defaults to `config/tester.conf`), validates config, configures `SIGINT`/`SIGPIPE`, binds listeners, runs main loop                        |
| **Config Parser**       | `src/ConfigParser.cpp`, `include/ConfigParser.hpp`                                                                    | Tokenizes and validates `server { }` and `location { }` blocks, checks duplicate `host:port` + `server_name`, resolves best-matching server/location             |
| **Event Loop & Server** | `src/Server.cpp`, `include/Server.hpp`                                                                                | Manages `_epoll_fd`, `_listen_ports`, `_client_map`, `_cgi_map`, `_zombies`, idle/CGI timeouts, partial `send()` responses, `POST` uploads, and `DELETE` |
| **HTTP Parser**         | `src/httpParser.cpp`, `include/HttpParser.hpp`                                                                        | Non-blocking state machine (`PS_REQUEST_LINE` -> `PS_HEADERS` -> `PS_BODY_*` -> `PS_COMPLETE`), URI decoding/normalization, cookie parsing, chunked decoding     |
| **Request Dispatch**    | `src/handleClientRead.cpp`, `src/client.cpp`                                                                          | Enforces allowed methods, redirects, per-location `client_max_body_size`, static/CGI/directory/upload classification                                                   |
| **Autoindex & Index**   | `src/Autoindex.cpp`, `include/Autoindex.hpp`                                                                          | Serves directory `index` files or generates sorted, XSS-escaped HTML directory listings                                                                                |
| **Response & Errors**   | `src/Responder.cpp`, `include/Responder.hpp`                                                                          | Serializes status lines, headers, `Set-Cookie` headers, redirects, custom/default error pages, and CGI outputs                                                         |
| **CGI Handler**         | `src/cgiStart.cpp`, `src/CgiReadOutput.cpp`, `src/cgiHelper.cpp`, `src/cgiOutputParsing.cpp`, `include/Cgi.hpp` | Builds RFC 3875 environment (`PATH_INFO`, `QUERY_STRING`, `HTTP_*`), forks/execs in script dir, streams stdin/stdout via `epoll`, parses CGI headers             |

---

## Instructions

### Prerequisites

- Linux with `c++` (GCC/Clang supporting `-std=c++98`) and `make`
- `python3` (for `.py` CGI scripts)
- Optional testing tools: `curl`, `siege`, `valgrind`, and 42's `./tester` / `./cgi_tester`

### Compilation

```bash
make
```

Available `Makefile` targets:

- `all` / `webserv`: Build the `webserv` executable (`-Wall -Wextra -Werror -std=c++98`)
- `clean`: Remove object files (`obj/`)
- `fclean`: Remove object files and `webserv`
- `re`: Clean rebuild

### Execution

Run with a specific configuration file:

```bash
./webserv config/default.conf
```

Or run without arguments (uses the default configuration path in `src/main.cpp`):

```bash
./webserv
```

Stop the server cleanly at any time with `Ctrl+C` (`SIGINT`).

### Configuration Example

```nginx
server {
    listen       127.0.0.1:8080;
    server_name  localhost;
    root         ./www;
    client_max_body_size 100M;

    error_page 404 /errors/404.html;

    location / {
        allowed_methods GET;
        index           index.html;
        autoindex       off;
    }

    location /uploads {
        allowed_methods POST DELETE;
        root            ./www/uploads;
        upload_store    ./www/uploads;
    }

    location /cgi-bin {
        allowed_methods GET POST;
        root            ./www/cgi-bin;
        cgi_pass        /usr/bin/python3;
        cgi_ext         .py;
    }
}
```

### Testing

- **Browser dashboard** (with `config/default.conf`): open `http://127.0.0.1:8080/` to test file upload (`POST`), deletion (`DELETE`), Python CGI, directory listing, redirects, error pages, and the cookie visit counter.
- **Basic `curl` checks**:
  ```bash
  curl -i http://127.0.0.1:8080/
  curl -i -X POST --data "hello 42" http://127.0.0.1:8080/uploads/demo.txt
  curl -i -X DELETE http://127.0.0.1:8080/uploads/demo.txt
  curl -i "http://127.0.0.1:8080/cgi-bin/test.py?user=42"
  ```
- **Official 42 tester**:
  ```bash
  ./webserv config/tester.conf
  ./tester http://localhost:8080
  ```
- **Chunked & large CGI Python test suites** (with `config/default.conf` on port `8080`):
  ```bash
  python3 Jtest_chunked.py
  python3 Jtest_large_cgi.py
  python3 big_request_body_CGI.py
  ```
- **Stress test with Siege**:
  ```bash
  siege -b -t 30s -c 50 http://127.0.0.1:8080/files/sample.txt
  ```
- **Memory & FD leak check**:
  ```bash
  valgrind --leak-check=full --track-fds=yes ./webserv config/default.conf
  ```

---

## Resources

### References

- [RFC 9110 / RFC 7230 — HTTP/1.1 Message Syntax and Routing](https://datatracker.ietf.org/doc/html/rfc7230)
- [RFC 3875 — The Common Gateway Interface (CGI/1.1)](https://datatracker.ietf.org/doc/html/rfc3875)
- [RFC 6265 — HTTP State Management Mechanism (Cookies)](https://datatracker.ietf.org/doc/html/rfc6265)
- [Linux `epoll(7)` Manual Page](https://man7.org/linux/man-pages/man7/epoll.7.html)
- [NGINX Configuration &amp; Directive Reference](https://nginx.org/en/docs/)
- [Beej&#39;s Guide to Network Programming](https://beej.us/guide/bgnet/)

### AI Usage

AI assistance was used selectively during development and review for the following tasks and modules:

- **Testing & documentation**: Writing Python verification scripts (`Jtest_chunked.py`, `Jtest_large_cgi.py`, `big_request_body_CGI.py`), auditing compliance against `Webserv_subject.pdf` and `webserv.pdf`, and drafting documentation (`README.md`, `EVALUATION_WALKTHROUGH.md`, `COOKIES_EXPLANATION.txt`).
