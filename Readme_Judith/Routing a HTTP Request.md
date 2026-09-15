
# **Routing a HTTP Request**

Your C++ webserv evaluates incoming **HTTP Requests** by their **Method** and **URI** path.\
Based on the server logic and routing rules defined in your webserv.conf (such as matching a /cgi-bin/ path or a .py file extension), the server determines how to fulfill the request:
  - **Static Files:** The server simply reads the file directly from disk (e.g., HTML, CSS, images like /images/logo.png) and sends its raw contents back to the client.
  - **CGI Scripts:** The server executes the script in a child process and sends the generated output back to the client.
<br>

## **HTTP Request Line**
```
GET /cgi-bin/calc.py HTTP/1.1
```
**Method:** Get\
**URI Path:** /cgi-bin/calc.py\
<br>

---
## **Server Config File**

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
<br>

**1. Step: Routing URI**\
The server checks the URI path against all available location blocks in the Config file.\
Longest Prefix Rule: The longest match wins!\
Example: "/cgi-bin/calc.py" will match "location /cgi-bin" best.
! Notice: This is only string comparison! The server has not touched the disk.\
It doesn't know whether calc.py actually exists, was deleted five minutes ago, or is actually a folder instead of a file.
<br>

**2. Step: Validate the Method (Permissions)**\
Once the location block is chosen, the server checks if the requested HTTP Method matches the `allowed_methods` for that directive.\
If your `webserv.conf` specifies `limit_except GET POST;` for that route, and a client sends a `DELETE` request, your server immediately stops processing and returns a `405 Method Not Allowed` HTTP response code.
<br>

**3. Filesystem Path Translation**\
If the method is allowed, the server maps the logical URI to a physical location on disk using either root or alias.\
With root=/var/www: Appends the full URI path → /var/www/cgi-bin/calc.py
<br>

**4. Step:  Filesystem Inspection (Resource Verification)**\
The server uses system calls (stat(), access()) on the translated disk path to verify what exists:
- Does it exist? If stat() returns -1 (ENOENT), return 404 Not Found.
- Is it a directory? -> does /index.html exist? (... will research more)
- Is it a file? Check permissions with access(); CGI might requiere -x permissions!
<br>


**5. Step:  Extension Matching (CGI Check)**\
The server inspects the trailing characters of the filename.\
It looks for a period followed by known extensions (e.g., .py, .cgi).\
It checks if the location block contains a CGI handler configuration for that extension (e.g., cgi_ext .py /usr/bin/python3).\
**If matched: Flags the request for CGI execution rather than standard static file reading.**
<br>


**6. Step: Execution**
With all checks passed, the server dispatches the request:\
**Static Path:**\
Opens the file descriptor, reads the bytes, determines the Content-Type via MIME types, and writes the HTTP response body back to the client socket.
**CGI Path:**\
Sets up pipes, forks a child process, populates environment variables, and runs execve() on the script or interpreter.It captures the script's output from the pipe, attaches HTTP Response Headers, and returns it to the client.\
<br>


<br>




