

---
### Config File

```
server {
    listen 8080;

    # Block A
    location /images/ {
        root /var/www/site;
        allowed_methods GET;
    }

    # Block B
    location /cgi-bin/ {
        root /var/www/scripts;
        allowed_methods GET POST;
        cgi_pass /usr/bin/python3;
    }
}
```


---

### **HTTP Request Line**
> `GET /cgi-bin/calc.py HTTP/1.1`\
\-Method: Get\
\-URI Path: /cgi-bin/calc.py\

**1. Routing**
- Your server compares the URI path against the directives inside webserv.conf
- Prefix Matching: the server checks if it matches a `location /cgi-bin/` rule.
- Extension Matching: If configured, it checks if the path ends in .py or .php

**2. Step 2: Validate the Method (Permissions)**\
Once the location block is chosen, the server checks if the requested HTTP Method is permitted for that specific location:\
\-GET: The client wants to retrieve data (read-only).\
\-POST: The client wants to submit data to be processed.\
\-DELETE: The client wants to remove a resource from the server.\
If your `webserv.conf` specifies `limit_except GET POST;` for that route, and a client sends a `DELETE` request, your server immediately stops processing and returns a `405 Method Not Allowed` HTTP response code.

**Step 3: Action Execution**\
If the method is allowed, the server executes one of two paths based on the route classification:
**Static File Handling**
\-Open the file on disk via C++ file I/O (std::ifstream).\
\-Read the file content.\
\-Send back 200 OK along with headers like Content-Type: image/png and Content-Length.\
**Dynamic Script Execution (CGI)**
\-Spawn a child process using system calls (fork() and execve()).\
\-Pass request data (like query parameters or POST body data) into the script via Environment Variables or standard input pipes (STDIN).\
\-Capture the script's output from standard output (STDOUT), attach HTTP headers, and return it to the client.\

**HTTP Request**

Your C++ webserv evaluates incoming requests solely by their HTTP Method and URI path.\
Based on routing rules defined in your webserv.conf (such as matching a /cgi-bin/ path or a .py file extension), the server determines how to fulfill the request:
  - **Static Files:** The server simply reads the file directly from disk (e.g., HTML, CSS, images like /images/logo.png) and sends its raw contents back to the client.
  - **CGI Scripts:** The server executes the script file on the backend system (e.g., Python, Bash) and sends the script's dynamically generated standard output back to the client.


To your C++ webserv, an incoming HTTP request is just a combination of a Method (e.g., GET, POST, DELETE) and a URI path (e.g., /api/status, /images/logo.png, /cgi-bin/calc.py). \
The web server determines whether to treat the request as a static file or as a script to execute based on its internal routing logic (e.g., matching a file extension like .py or a URL path like /cgi-bin/).\
Your server doesn't know or care how the browser generated that request—it only checks if the URI maps to a script in your webserv.conf.


