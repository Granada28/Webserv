# CGI - Common Gateway Interface

## General Info about CGI

### Definition

CGI is an interface protocol (a standardset of rules (RFC 3875)) from 1993, that allows a web server to talk to external programs.\
Back then, servers could only do basic web tasks: listen to network ports, read strings, and serve static HTML pages.\
If you wanted a **dynamic website** (like a guestbook or a calculator), the Webserver didn't know how to do math or process data. CGI was invented to solve this.\
\
CGI is the grandfather of modern dynamic web content. By implementing it, you learn exactly why we moved to FastCGI and WSGI:\
**Process creation is expensive!**

The subjects requirements (fork,pipe,execve) force you to manually implement the CGI protocol from scratch. Your Webserver will mimic the web of the early 90s, where running external scripts required a full process lifecycle for each incoming request.
Because classic CGI was incredibly slow and risky, companies tried to invent faster alternatives soon to keep the server from crashing. CGI is **not** how modern production web servers typically operate today.

---
### Use
- A Webserver can run their own Scripts(for Scripts see below) that often take Client data as input **before** sending data back to the Client.
- **Without Server Side Scripts, your Webserver can only send files that already exist on the server.**\
It could not react to user input, cannot query a database, and cannot compute dynamic data.
- It is usually written in Node.js, Python.py, PHP.php, Ruby.rb, ...

---
### RFC 3875

A CGI script can be an interpreted script, a shell script, a compiled binary,  or any other executable object.\
**RFC 3875** defines a CGI program abstractly as an executable entity:

>"A CGI script is invoked by an HTTP server, usually to process a user request, and generates a response. The term 'script' is used for historical reasons; it does not imply that the script must be written in an interpreted language." (Section 1.2)

**RFC 3875** defines CGI execution as a strict input/output contract, treating the script itself as a black box.\
The RFC only specifies the high-level requirement:
- The script must run in a separate, isolated execution context.
- It must receive data via defined channels (environment variables, standard input stdin, and command-line arguments argv)
- The server must capture output from the Scripts standard output.\

The specific implementation is up to the Host and their OS.

---
### **RFC 3875** in detail and in UNIX context:

**0 Process creation**
>For every incoming request, the server must spawn and run the target script as a separate, isolated process.\
How that is done, is up to the user. 42 Webserv Subject requires fork, dup and exec.

**1 Environment Variables** 
>(Meta-Variables): The server must populate a standardized set of environment variables and pass this to cripts process (e.g., REQUEST_METHOD, QUERY_STRING, CONTENT_LENGTH, SCRIPT_NAME, SERVER_PROTOCOL). This is for security reasons but also for portability. No matter which host runs the cgi script, it will always have its env data ready as expected.

**2 Command-Line Arguments argv[]**
>For indexed queries, the server must parse the query string and supply the arguments directly to the execve() command-line argument vector argv[]. In all other cases, command-line arguments are either omitted but they can also be implementation-defined.
>>Passing untrusted remote input directly into argv[] creates severe argument injection and flag confusion attacks. While execve() protects Against Shell Injection, it cannot stop the program itself from interpreting leading hyphens (- or --) as its own configuration flags or execution options.\
>>**It is notoriously unsafe, and it is widely considered one of the worst design decisions in the history of web standards. The most famous real-world fallout from this exact RFC is the The PHP-CGI Vulnerability (CVE-2012-1823). The authors of RFC 3875 knew there was a risk, but their safeguard was not mandatory**\
>>Section 4.4 states:\
"The server SHOULD NOT provide a command-line with an argument that starts with a '-' character, or contains characters that have special meaning to the command interpreter..."\
>>**Modern Reality:**\
Today, practically all production web servers either completely disable argv command-line argument population, explicitly strip any parameter starting with -, or use modern application interfaces (like FastCGI, WSGI, or reverse proxies) that abandon CGI's command-line argument passing altogether.\
>>**Example:**\
Suppose your C++ code searches a server log file via grep for a term supplied by the user:
Intended input for argv[1]: "_error404"  but Attacker requests: "-f/etc/shadow" causing grep to treat the search term as the -f flag to read patterns from the file /etc/shadow and leaking its contents in error messages or search output.

**3 Standard Input (stdin)**
>If the request includes a message body (such as in a POST or PUT), the server must pipe that data directly to the script’s stdin channel up to CONTENT_LENGTH bytes.

**4 Standard Output (stdout)**
>  The server must capture the script’s standard output. The script is responsible for printing the response header, followed by a blank line (\r\n\r\n) and an optional body. The RFC specifies three distinct output types based on what headers the script produces:
>>**Document Response (Most Common):**\
Returns a rendered page or asset directly to the client. Requires at least a Content-Type: header.

>>**Local / Client Redirect**\
**Local Redirect**: Not for 42. It meand re-dispatching a request internally without browser involvement.\
**Client Redirect:** Yes, but keep it basic. If the CGI script outputs a Location header, your server should just return an HTTP/1.1 302 Found Status along with that Location: header back to the browser. Many evaluation tests check if your server preserves headers emitted by the script.

>>**Non-Parsed Headers (NPH):**\
 Not relevant for our 42 Project. If the script binary name begins with nph- (e.g., nph-stream.cgi) the server must completely bypass its own HTTP header processing.

**5 Error Handeling**
>**Process Exit Status:**\
The RFC requires the server to monitor the process termination status. If the script crashes, segfaults, or exits with a non-zero code before outputting valid headers, the server must discard the broken output and return an HTTP 500 Internal Server Error.\
>**Standard Error (stderr):**\
Never send stderr ouput to the Webclient! The server must provide an open stderr descriptor. The RFC directs the server to pipe stderr directly into server error logs for debugging.

----
### Practical Questions on CGI

#### 💡 **What programs does CGI execute?**
Because CGI uses **exec()**, it can technically execute any executable or script file that exists on the host system.\
Based on ***how*** they run, there are tw types of programs: ***(Look up "Scripts vs Programs.md")***
1. **Compiled Binaries** (Native Programs)\
  -> Run directly on the machine and has access to the Servers memory.
2. **Scripts** \
  ->They run through an interpreter.

#### 💡**What data type can a CGI Script generate?**
While HTML was the most common output in the 1990s, a CGI script can output absolutely any data type, as long as it specifies the correct header.
  -> Content-Type: application/json; image/png; text/plain; text/HTML; 
  -> Location: login.html (Instead of content, a CGI script can output a Location header to tell the web server to instruct the browser to redirect to a different page.)

#### 💡 **What does a CGI Script send back to the server?**
The CGI protocol requires the external program to send
  - its own Content-Type header
  - followed by a blank line (\r\n\r\n)
  - followed by the actual content (the HTTP response body)
It therefore does not generate the entire raw HTTP response.

**Your server** must prepend the actual HTTP protocol status line (e.g., HTTP/1.1 200 OK) and append standard server headers (like Server: Webserv/1.0 and Date: Thu, 13 Aug 2026 ...).

#### 💡**What are the requiered env variables I need to pass to my child process/The Script?**

Per RFC 3875 mandatory are:

| Variable | Source / Description | Example Value |
| :--- | :--- | :--- |
| `GATEWAY_INTERFACE` | CGI specification version | `CGI/1.1` |
| `SERVER_PROTOCOL` | Protocol version of request | `HTTP/1.1` |
| `SERVER_SOFTWARE` | Server name and version | `webserv/1.0` |
| `REQUEST_METHOD` | HTTP verb | `GET, POST, DELETE` |
| `SCRIPT_FILENAME` | Absolute path to target script on disk | `/var/www/html/script.php` |
| `SCRIPT_NAME` | URI path to target script | `/script.php` |
| `PATH_INFO` | Extra path trailing the script name | `/extra/path` |
| `QUERY_STRING` | Everything after `?` in the URL | `user=42&action=edit` |
| `CONTENT_TYPE` | Content-Type header (for POST/PUT body) | `application/x-www-form-urlencoded` |
| `CONTENT_LENGTH` | Decoded payload size in bytes | `1024` |
| `REDIRECT_STATUS` | Required by php-cgi to prevent direct invocation | `200` |
| `REMOTE_ADDR` | Client IP address | `127.0.0.1` |
| `HTTP_*` | Custom client HTTP headers mapped to `HTTP_HEADER_NAME` | `HTTP_USER_AGENT` |



## Executing a CGI Script

>**`int execve(const char *path, char *const argv[], char *const envp[]);`**\
> **execve()** is a low-level OS function. **It can ONLY execute binary programs.**\
**There are 2 CGI Execution Scenarios on a WebServer.**\
1: Execute directly (Compiled Binary or A Script with Shebang)\
2: Execute through an Interpreter (Interpreted Script (.py))


### **1. Executing an Executable (.cgi):**

**.cgi is a **Label** used by WebServers, not a format!**\
The Underlying format can be:
1. A plain-text **Script** whose very first line ***must be a valid*** **Shebang** (e.g., #!/usr/bin/env python3 or #!/bin/bash).
2. A compiled **Binary** from languages like C, C++ with a **.cgi** extension.\
(e.g. $gcc hello.c -o hello.cgi)

**Every .cgi program interfaces with the WebServer through standard POSIX streams and environment variables (CGI Protocoll):**
- **GET** requests: Incoming query parameters are passed in via the QUERY_STRING environment variable.
- **POST** requests: The request body is fed directly into the CGI process's Standard Input
- The program writes its entire **HTTP response** to Standard Output. The CGI program must output at least one valid **HTTP header**. It must print an **empty line** (\r\n\r\n or \n\n) immediately after the headers to mark where the response body begins.
- It must have executable and read permissions.
- CGI RUle: For every incoming HTTP request targeting a .cgi file, the web server creates a **new process** (fork + execve), which terminates as soon as the response is written.
- Enviroment: A .cgi process does not inherit the users shell variables, but a **controlled environment** populated by the WebServers metadata


**Compiled Binary with no .cgi ending (rare):**\
When the file is a compiled executable (like C/C++), the Operating System runs it directly via `execve()`, the path is the path to the executable, no arguments required.\
C Binaries usually dont have an exetension. If a file or extension is not explicitly configured in your .conf file, do not execute it. So you should define for your server, what extension a c executable should have, to identify it.


**Implementation**
```c
// Target: Executable file
const char *path = "/var/www/cgi-bin/hello.cgi";

char *argv[] = {
    (char *)"/var/www/cgi-bin/hello.cgi", // argv[0]: Path to the executable binary
    NULL                                  // No extra arguments required
};

char *envp[] = {
    (char *)"REQUEST_METHOD=GET",
    (char *)"QUERY_STRING=name=alice",
    NULL                                  // NULL-terminated environment
};

execve(path, argv, envp);
```

### **2. Executing an Interpreted Script (.py)**

>Plain text files cannot be executed directly by the OS kernel. They require an interpreter binary (e.g., /usr/bin/python3) to read and parse the file.
Possible Naming conventions (linux):
- .cgi
- .py
- .bin
- .sh
- ...

```c
// Target: Interpreter binary
const char *path = "/usr/bin/python3";

char *argv[] = {
    (char *)"/usr/bin/python3",           // argv[0]: Path to the interpreter
    (char *)"/var/www/cgi-bin/hello.py",  // argv[1]: Path to the script file
    NULL                                  // NULL-terminated array
};

char *envp[] = {
    (char *)"REQUEST_METHOD=GET",
    (char *)"QUERY_STRING=name=alice&age=25",
    (char *)"SERVER_PROTOCOL=HTTP/1.1",
    NULL                                  // NULL-terminated environment
};

execve(path, argv, envp);
```

>**1**  The Script is an executable: 


Make it an executable: 
> chmod +x hello.cgi
```
// Executable: /var/www/cgi-bin/hello.cgi (Compiled C/C++ program)

const char *path = "/var/www/cgi-bin/hello.cgi";

char *argv[] = {
    (char *)"/var/www/cgi-bin/hello.cgi", // argv[0] is the executable path
    NULL                                  // No extra arguments needed!
};

execve(path, argv, envp);
```


The .py file must be run via an intepretator, that takes the .py file as input.


Language interpreters are software packages installed by users or system administrators.\
Most **Linux** distributions come with Python 3 pre-installed (/usr/bin/python3).\
Modern **macOS** systems do not ship with Python pre-installed by default\
**Windows** never includes Python by default\
If your script is a .py or .php file, the operating system cannot execute text files directly on its own. It needs an interpreter program (like /usr/bin/python3 or /usr/bin/php-cgi) to read and run the code inside the file.

An interpreter is simply an installed, compiled program (like /usr/bin/python3 or /usr/bin/php-cgi) whose job is to read a plain text file containing code, translate it line by line on the fly, and execute those instructions.


`const char* path` => absolute path to the script/executable to run\
```
const char *path = "/usr/bin/python3";
```

`char *const argv[]` => Command-line arguments\
argv[0] MUST be the executable name/path.\
argv[1] is the script to run.\
The last element MUST be NULL.
```
char *argv[] = {
        (char *)"/usr/bin/python3",
        (char *)"/var/www/cgi-bin/hello.py",
        NULL 
    };
```

`char *const envp[]` => Environment variables created from HTTP request\
When running a CGI script via **execve()**, the C System call wipes out your child process's code and memory and replaces it with the script code itself.
To pass down data to the Script, you need to construct a **custom char envp** array with **key-value** pairs.\
Each string must be formatted as "KEY=VALUE".\
The last element MUST be NULL.
```
char *envp[] = {
        ....
        (char *)"REQUEST_METHOD=GET",
        (char *)"QUERY_STRING=name=alice&age=25",
        (char *)"SERVER_PROTOCOL=HTTP/1.1",
        ...,
        NULL 
    };
```







### HTTP CGI Requests

#### **💡 GET Requests (Query Strings)**
The 42 webserv subject requires your server to handle GET requests and support CGI execution.\
In an HTTP GET request, there is typically no body at all. Instead, the query string is part of the Request-URI (the URL itself).\
Query strings are the standard way data is passed to CGI scripts during a GET request.

A query string consists of `key-value` pairs appended to the end of a URL, separated from the path by a question mark (`?`). Multiple key-value pairs are separated by ampersands (`&`).

**Location:** Encoded directly into the URL target.\
**CGI Passing Method:** Passed to the CGI script via the QUERY_STRING environment variable before calling execve().

```
HTTP 
GET http://example.com/cgi-bin/script.py?name=alice&age=25
    └──────────────────────────────────┘ └───────────────┘
              URL Path                    Query String
Host: example.com
User-Agent: Mozilla/5.0
...
(empty line - no request body)

```

#### **💡 POST Requests (Request Body)**

**Location:** Carried in the HTTP request body after the headers (\r\n\r\n).\
**CGI Passing Method:** The server writes the request body into a pipe connected to the CGI script's standard input (stdin).

❓❓❓ **How does my Script receive envp?**

❓❓❓ **How does my Webserver parse a HTTP Request?**

Step 1: Receiving & Parsing the Raw Socket Data
- Method: POST
- URI Path: /delete-account
- Headers: Host: example.com, 
Content-Type: application/x-www-form-urlencoded, 
Cookie: session_id=abc123xyz890
- Content-Length / Request Body:
CONTENT_LENGTH=32
reason=too_expensive&confirm=yes (raw string gets written into the standard input (stdin) pipe of the CGI script.)

Step 2: Route Matching & CGI/Handler Execution
- Your Webserver checks its **webserv.conf** configuration file to see how /delete-account is mapped:
1. If handled natively inside C++:
Your server passes the parsed request object directly to a C++ handler function registered for /delete-account.
2. If handled by CGI (e.g., Python/PHP script)
  - webserv calls fork() and execve() to spawn an external process running a file like ./cgi-bin/delete_account.py
  - webserv sets Environment Variables for the child process:
    REQUEST_METHOD=POST
    HTTP_COOKIE=session_id=abc123xyz890
    CONTENT_TYPE=application/x-www-form-urlencoded
    CONTENT_LENGTH=32
  - webserv writes the request body (reason=too_expensive&confirm=yes) into the standard input (stdin) pipe of the CGI script.


  - Input fields `<input>`
  - Submit Button `<button>`
- The action attribute tells the browser where to direct the user's data when the submit button is clicked.
- At its core, action accepts a URL, and URLs can use different schemes or be hijacked locally. It can point to mailto:, inline JavaScripts

>  `<form action="/cgi-bin/calc.py" method="GET">`

-> Tell Browser points to the server because of the leading slash (/) at the start of the path: /cgi-bin/calc.py.

```
HTML with Server Side Script:
<!DOCTYPE html>
<html>
<body>
  <h2>Calculate Square Root</h2>
  
  <!-- Point the form action to your script -->
  <form action="/cgi-bin/calc.py" method="GET">
    <label for="num">Enter a number:</label>
    <input type="number" id="num" name="number_input">
    <button type="submit">Calculate</button>
  </form>
</body>
</html>
```

- When User submits the HTML form, your browser reads the action attribute (/cgi-bin/calc.py) and uses it to build a raw HTTP network request to send to the server:





---

>**Server Side Scripts:**

- A web servers can run their own scripts **before** sending data back to the browser.
- The file extension (.py, .php, .rb) tells the host server how to handle the incoming request before returning the final output.
- It is usually written in Node.js, Python, PHP, Ruby, ... .
- **Without Server Side Scripts, your Webserver can only send files that already exist on the server.**
- A website without CGI cannot react to user input, cannot query a database, and cannot compute dynamic data.

A Script processes User Input, interacts with databases, enforces security, and then generates either:
  1. Pure HTML Code:
    - Server Sider Rendering - traditional Web
    - the server does all the assembly work
    - the server sends fully formed HTML text payload over network
  2. Data (JSON): 
    - Client Side rendering - modern Apps
    - Raw data sent to a client-side script (like React or a mobile app) to render on the screen.
    - The client-side script running in your browser receives that JSON object, creates new HTML elements dynamically in memory, and injects them into the DOM





**When does a User activate a CGI Script?**
You can write a standard HTML page (index.html) with an interactive form. 
The **action** attribute tells the browser which script to run when the user clicks the submit button.


1. You enter http://localhost/index.html in your browser. (TCP Handshake; Server sends Back .html file)
2. You type 16 into the box and click Calculate.
3. The browser automatically converts your form input into a URL request:
    http://localhost/cgi-bin/calc.py?number_input=16
4. Your C++ webserv receives this request: /cgi-bin/calc.py
   forks a child process,
   Child Process runs the script via execve(), writes output to pipe.
   Your main server process calls read on the pipe.
   It reads the  raw script output from the  pipe.
   It parses the raw script's Content-Type header to construct a full HTTP response.
   It sends this string over the socket to the client, and the browser renders it visually.

Your Backend Script (calc.py):
Python
#!/usr/bin/env python3
import cgi
import math

# Parse the number sent by the HTML form
form = cgi.FieldStorage()
val = float(form.getvalue("number_input", 0))
result = math.sqrt(val)

# Return the HTML response
print("Content-Type: text/html\r\n\r\n")
print(f"<html><body><h1>The square root of {val} is {result}</h1></body></html>")





-----

## **action**

❓❓❓ **Why do I need to know about action?**

\- You only need to understand `action` conceptually, so you can write working HTML test files
\- scripts are not triggered exclusively through the action attribute.
\- `action` is an HTML attribute that specifically belongs to the `<form>` tag.\
\- it almost always works alongside a submit button `<button>`

```
HTML
<form action="/delete-account" method="POST">
  <label>Why are you leaving?</label>
  <input type="text" name="reason" value="too_expensive">
  
  <input type="hidden" name="confirm" value="yes">
  
  <button type="submit">Delete Account</button>
</form>
```

When the user clicks submit button, **the browser** generates an HTTP Request and packages the input fields as **key-value pairs** separated by &.\
=> This will be the **Body of the HTTP Request**:
>reason=too_expensive&confirm=yes


HTTP Request when User clicks Submit button:
```
HTTP
POST /delete-account HTTP/1.1
Host: example.com
Content-Type: application/x-www-form-urlencoded
Cookie: session_id=abc123xyz890

reason=too_expensive&confirm=yes // Request Body (form data)
```





---
### Examples

#### **💡 Server Side Scripts Examples:**
  - Authentication
  - Process payments
  - Database Queries & Search Filtering
  - File Uploads & Image Processing
  - Sending Automated Emails (like forgot password, webserver connects with email server)

---
### Programs and Scripts
#### **💡 There was a time where developers wrote all of their dynamic web content in C - they did not use Scripts rightaway!**
When CGI first came out:
1. The developer wrote a C program that could take as inpput a query string from an HTTP request and.\
2. The C program was compiled, and the binary file was put inside a specieal folder on the server (usually named /cgi-bin/).\
3. When a user visited the page, the web server used fork() and execve() to run that raw C binary directly.\
->Problem with C:  
- Crash Problem: Handling user input safely in C is notoriously difficult. A single string could crash the program or even expose the entire server to hackers. Crashing the program could crash the server!
- Compilation Nightmare: rewrite the C code, recompile it on the local machine, and re-upload the new binary to a running server (hot deployment) is nervewracking: "Text File Busy" Error, Shared Library Conflicts, Architecture Mismatches of developers machine to server machine
#### **💡 The Solution: Scripts - How Developers Solved the C Binary Problem**
**Transition to Scripting Languages** (Perl, PHP, Python): Instead of compiling raw binaries for specific OS architectures, they deployed plain-text scripts. Interpreters handle string manipulation, dynamic memory, and garbage collection automatically—turning fatal segfaults into safe, catchable exceptions. Easy updating the logic: The moment you save the Scripts text file, on the very next HTTP request the interpreter automatically runs your updated logic.