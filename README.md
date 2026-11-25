*This project has been created as part of the 42 curriculum by jpaselt, tanschpe, maeglin.*

# Webserv

## Description

**Webserv** is a lightweight, non-blocking HTTP/1.1 web server written in **C++98** without external libraries. Inspired by NGINX, its goal is to implement the core mechanics of an HTTP server from scratch: single-loop socket multiplexing via Linux `epoll`, incremental HTTP request parsing, NGINX-style virtual host and route matching, static file serving, file uploads and deletions, directory autoindexing, HTTP redirections, asynchronous full-duplex CGI execution, and session/cookie management.

### Features

- **Single-loop non-blocking I/O**: One `epoll_wait()` event loop (`Server::epollLoop()`) monitors all listening sockets, active client connections, and CGI stdin/stdout pipes simultaneously for both read (`EPOLLIN`) and write (`EPOLLOUT`) readiness, paired with periodic non-blocking sweeps (`Server::timeoutMonitor()`).
- **Multi-port & Virtual Hosting**: Listens on multiple `host:port` endpoints concurrently and selects matching `server` blocks using the `Host` header (`server_name`), with first-matching-port fallback.
- **HTTP/1.1 Protocol Support**:
  - Supports configured route methods `GET`, `POST`, and `DELETE` (plus header-only `HEAD` framing support; returns `501 Not Implemented` for unsupported methods and `405 Method Not Allowed` with an `Allow` header when disallowed on a route).
  - Persistent connections (`Connection: keep-alive` / `close`), HTTP request pipelining, and graceful drain mode for `413 Payload Too Large` rejections.
  - Incremental `Content-Length` and `Transfer-Encoding: chunked` body parsing (supporting chunk extensions, overflow protection, and split TCP reads).
  - Configurable `error_page` files with built-in HTML fallback error responses across HTTP status codes.
- **Routing, Validation & Static Content**:
  - Longest-prefix `location` matching with per-location `root`, `index`, `autoindex` (`on`/`off`), `allowed_methods`, `client_max_body_size`, `upload_store`, and HTTP `return` redirects (`301`/`302`).
  - URI percent-decoding and path normalization rejecting directory traversal (`/../` -> `400 Bad Request`).
  - Strict dotted-decimal IPv4 (`isValidIPv4()`) and port range (`1–65535`) validation on `listen` directives.
- **Asynchronous Full-Duplex CGI & Memory Efficiency**:
  - Executes CGI programs in forked child processes (`fork()` + `chdir()` into the script directory + `execve()`) using non-blocking stdin/stdout pipes registered in `epoll`.
  - Streams large request and response payloads (100 MB+) using zero-copy CGI body offsets (`body_offset`), eager request-body release during `writeCgi()`, and C++98 `swap-to-shrink` above 64 KiB on keep-alive buffers.
  - Enforces activity-based CGI timeouts (`504 Gateway Timeout`), handles crashes or malformed CGI headers (`502 Bad Gateway`), and reaps finished child processes without zombies.
- **Bonus Features**:
  - **Cookies & Server-Side Session Management**: Parses incoming `Cookie` headers into `HttpRequest::cookies`, emits multiple `Set-Cookie` headers via `Response::addCookie()`, forwards CGI `Set-Cookie` headers, and serves an in-memory `/session` endpoint (`GET`, `POST`, `DELETE`) backed by `Server::_sessions` with an `HttpOnly` session cookie (`webserv_sid`), automatic 1-hour expiry, interactive controls in `www/index.html`, and a PHP cookie counter demo in `www/cgi-php/cookie_session.php`.
  - **Multiple CGI Systems**: Supports Python CGI (`/usr/bin/python3`, `.py`), PHP CGI (`/usr/bin/php-cgi`, `.php`), compiled CGI test binaries (`./cgi_tester`, `.bla`), and directly executable `.cgi` binaries.

### Technical Choices & Architecture

| Component                               | Files                                                                                                                     | Responsibility                                                                                                                                                                     |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Entrypoint & Shared Constants** | `src/main.cpp`, `include/Webserv.hpp`                                                                                 | Parses CLI config path (defaults to `config/tester.conf`), validates configuration, sets `SIGINT`/`SIGPIPE`, binds listeners, defines shared limits/globals, runs event loop |
| **Config Parser**                 | `src/ConfigParser.cpp`, `include/ConfigParser.hpp`                                                                    | Tokenizes and validates `server { }` and `location { }` blocks, enforces strict IPv4/port syntax and duplicate `server_name` checks, resolves matching servers and locations |
| **Event Loop & Server**           | `src/Server.cpp`, `include/Server.hpp`                                                                                | Manages `_epoll_fd`, `_listen_ports`, `_client_map`, `_cgi_map`, `_zombies`, `_sessions`, partial `send()`, timeouts, `POST` uploads, `DELETE`, and `/session` |
| **HTTP Parser**                   | `src/httpParser.cpp`, `include/HttpParser.hpp`                                                                        | Non-blocking state machine (`PS_REQUEST_LINE` -> `PS_HEADERS` -> `PS_BODY_*` -> `PS_COMPLETE`), URI decoding/normalization, cookie parsing, direct hex chunked decoding    |
| **Client State & Dispatch**       | `src/handleClientRead.cpp`, `src/client.cpp`, `include/Client.hpp`                                                  | Holds per-connection state, selects virtual host and `client_max_body_size`, checks allowed methods and redirects, classifies static/CGI/directory/upload/delete targets         |
| **Autoindex & Index**             | `src/Autoindex.cpp`, `include/Autoindex.hpp`                                                                          | Serves configured `index` files or generates sorted, HTML-escaped directory listings                                                                                             |
| **Response & Errors**             | `src/Responder.cpp`, `include/Responder.hpp`                                                                          | Serializes HTTP status lines, headers, `Set-Cookie` headers, redirects, custom/default error pages, and zero-copy CGI responses                                                  |
| **CGI Handler**                   | `src/cgiStart.cpp`, `src/CgiReadOutput.cpp`, `src/cgiHelper.cpp`, `src/cgiOutputParsing.cpp`, `include/Cgi.hpp` | Builds RFC 3875 environment (`SCRIPT_FILENAME`, `PATH_INFO`, `QUERY_STRING`, `HTTP_*`), forks/execs in script dir, streams pipes via `epoll`, parses CGI headers         |

---

## Instructions

### Prerequisites

- Linux with `c++` (GCC or Clang supporting `-std=c++98`) and `make`
- `python3` (for `.py` CGI scripts)
- `php-cgi` (optional, for `/cgi-php` PHP CGI bonus scripts)
- Optional testing tools: `curl`, `siege`, `valgrind`, and 42's `./tester` / `./cgi_tester` binaries

### Compilation

```bash
make
```

Available `Makefile` targets (compiled with `-Wall -Wextra -Werror -std=c++98 -Iinclude -g`):

- `all` / `webserv`: Build the `webserv` executable
- `clean`: Remove object files (`obj/`)
- `fclean`: Remove object files and `webserv`
- `re`: Full clean rebuild

### Execution

Run with a specific configuration file:

```bash
./webserv config/default.conf
```

Or run without arguments (defaults to `config/tester.conf` in `src/main.cpp`):

```bash
./webserv
```

Stop the server cleanly at any time with `Ctrl+C` (`SIGINT`).

### Configuration

`webserv` uses an NGINX-inspired block syntax (`server { ... }` and `location <path> { ... }`). `listen` directives accept either a bare port (`8080`) or a strict dotted-decimal IPv4 address and port (`127.0.0.1:8080`); hostnames such as `localhost` are rejected in `listen`.

Example based on `config/default.conf`:

```nginx
server {
    listen               127.0.0.1:8080;
    server_name          localhost webserv.local;
    root                 ./www;
    client_max_body_size 101M;

    error_page 404 /errors/404.html;

    location / {
        allowed_methods GET;
        index           index.html;
        autoindex       off;
    }

    location /files {
        allowed_methods GET;
        autoindex       on;
    }

    location /uploads {
        allowed_methods      GET POST DELETE;
        root                 ./www/uploads;
        upload_store         ./www/uploads;
        autoindex            on;
        client_max_body_size 50M;
    }

    location /cgi-bin {
        allowed_methods GET POST;
        root            ./www/cgi-bin;
        cgi_pass        /usr/bin/python3;
        cgi_ext         .py;
    }

    location /cgi-php {
        allowed_methods GET POST;
        root            ./www/cgi-php;
        cgi_pass        /usr/bin/php-cgi;
        cgi_ext         .php;
    }

    location /session {
        allowed_methods GET POST DELETE;
    }

    location /old {
        return 301 /;
    }
}
```

### Testing

- **Browser dashboard** (with `config/default.conf`): open `http://127.0.0.1:8080/` to interactively test file uploads (`POST`), deletions (`DELETE`), Python CGI, PHP CGI, server-side sessions and cookies, routes, redirects, and custom error pages.
- **Basic & bonus `curl` checks**:
  ```bash
  # Static file & autoindex
  curl -i http://127.0.0.1:8080/
  curl -i http://127.0.0.1:8080/files/

  # Upload, retrieve & delete
  curl -i -X POST --data "hello 42" http://127.0.0.1:8080/uploads/demo.txt
  curl -i http://127.0.0.1:8080/uploads/demo.txt
  curl -i -X DELETE http://127.0.0.1:8080/uploads/demo.txt

  # Multipart form upload (stored under the client's filename)
  curl -i -F "file=@www/files/sample.txt" http://127.0.0.1:8080/uploads/

  # Multi-CGI (Python & PHP)
  curl -i "http://127.0.0.1:8080/cgi-bin/test.py?user=42"
  curl -i "http://127.0.0.1:8080/cgi-php/hello.php?from=curl"

  # Server-side sessions & cookies
  curl -i -c cookies.txt -X POST --data "max" http://127.0.0.1:8080/session
  curl -i -b cookies.txt http://127.0.0.1:8080/session
  curl -i -b cookies.txt -X DELETE http://127.0.0.1:8080/session
  curl -i -c cookies.txt -b cookies.txt http://127.0.0.1:8080/cgi-php/cookie_session.php

  # CGI only executing inside www/cgi-x
  curl -i "http://localhost:8080/cgi-bin/toDelete.py"
  
  # CGI testing
  @duplex_echo
    curl -i -X POST -d "hello from curl" http://localhost:8080/cgi-bin/duplex_echo.py
  @duplex_echo big
	head -c 5242880 /dev/urandom > /tmp/test5m.bin && \
	curl -s -X POST --data-binary @/tmp/test5m.bin http://127.0.0.1:8080/cgi-bin/duplex_echo.py --output /tmp/out5m.bin && \
	wc -c /tmp/out5m.bin
  
  @Query
  curl -i "http://localhost:8080/cgi-bin/query.py?name=alice&role=admin"


  #Parsing
  - Path traversal
  curl -i --path-as-is http://localhost:8080/../../..
  curl -i --path-as-is http://localhost:8080/%2e%2e/%2e%2e/etc/passwd



  ```
- **Virtual hosting with `curl`** (`config/default.conf` serves three virtual hosts across ports `8080` and `8081`):
  ```bash
  # Using --resolve (matches the 42 evaluation checklist, no /etc/hosts edit needed)
  curl -s --resolve webserv.local:8080:127.0.0.1 http://webserv.local:8080/ | grep "<title>"
  curl -s --resolve test.local:8080:127.0.0.1 http://test.local:8080/ | grep "<title>"
  curl -s --resolve secondary.local:8081:127.0.0.1 http://secondary.local:8081/ | grep "<title>"

  # Or by passing an explicit Host header
  curl -s -H "Host: localhost" http://127.0.0.1:8080/ | grep "<title>"
  curl -s -H "Host: test.local" http://127.0.0.1:8080/ | grep "<title>"

  # Unknown Host falls back to the first server block listening on that port
  curl -s -H "Host: unknown.local" http://127.0.0.1:8080/ | grep "<title>"
  ```
- **Official 42 tester**:
  ```bash
  ./webserv config/tester.conf
  ./tester http://localhost:8080
  ```
- **Chunked & large CGI Python test suites** (against `config/default.conf` on port `8080`):
  ```bash
  python3 tests/judith_tests/Jtest_chunked.py
  python3 tests/judith_tests/Jtest_large_cgi.py
  python3 tests/judith_tests/big_request_body_CGI.py
  ```
- **Stress test with Siege**:
  ```bash
  siege -b -t 30s -c 50 http://127.0.0.1:8080/files/sample.txt
  ```
- **Memory & FD leak check** (`ulimit -n 1024` avoids Valgrind FD-table overhead on systems with high default limits):
  ```bash
  ulimit -n 1024 && valgrind --leak-check=full --track-fds=yes ./webserv config/default.conf
  ```

---

## Resources

### References

- [RFC 9110 / RFC 7230 — HTTP/1.1 Semantics, Message Syntax, and Routing](https://datatracker.ietf.org/doc/html/rfc7230)
- [RFC 3875 — The Common Gateway Interface (CGI/1.1)](https://datatracker.ietf.org/doc/html/rfc3875)
- [RFC 6265 — HTTP State Management Mechanism (Cookies)](https://datatracker.ietf.org/doc/html/rfc6265)
- [Linux `epoll(7)` Manual Page](https://man7.org/linux/man-pages/man7/epoll.7.html)
- [NGINX Configuration &amp; Directive Reference](https://nginx.org/en/docs/)
- [Beej&#39;s Guide to Network Programming](https://beej.us/guide/bgnet/)

### AI Usage

AI assistance was used selectively during development, debugging, and documentation for the following specific tasks and modules:

- **Code cleanup, testing & documentation**: Auditing for unused functions and non-allowed symbols, writing Python test scripts (`tests/judith_tests/Jtest_chunked.py`, `tests/judith_tests/Jtest_large_cgi.py`, `tests/judith_tests/big_request_body_CGI.py`), verifying compliance against the 42 subject and evaluation scale, and drafting `README.md`.
