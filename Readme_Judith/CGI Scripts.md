# SCRIPTS

**Client-side** and **Server-side** Scripts differ primarily in\

  **1. Where the execution occurs**\
  **2. What resources the code can access**


**What a browser does with a script while parsing the HTML is completely separate from what your web server does with a script:**

>**Client Side Scripts**

Client-side scripts
 - written directly inside an HTML file with `<script>` tags 
 - or imported from external .js files
get are downloaded from the Server by the browser and are **executed locally** inside the Browser on your machine, when loading or interacting with the page.\
When the browser encounters a `<script>` tag, it halts HTML parsing, downloads the .js file, executes it (**parser blocking**),\
and only then continues parsing the remaining HTML.\
To prevent scripts from freezing the page download and parsing, devveopers use two main attributes: \<script async\> and \<script defer\>.
**Executing a JavaScript**  means loading it (like "compiling") into the Browsers Ram memory, so that it is ready to use, once the page has loaded.\ 
When user interacts with the page, the JavaScript (most common) functions get triggered.\

The Webserver sends the actual raw source code files over the network to the user's browser. That is why:
**Anyone accessing the website has complete access to view, download, copy, and modify the Scripts source code using standard browser tools like DevTools (F12), "View Page Source", or network inspectors.**


**Client Side Script Examples:**
  - Checking password strength
  - verifying email formatting
  - Changing to Dark Theme
  - DropDown Menu
  - Liking A Post, Loading more Comments
  - Saving user preferences locally on their device
  - Handling drag-and-drop file uploads Interface

---

❓❓❓ **Query Strings**
The 42 webserv subject requires your server to handle GET requests and support CGI execution. Query strings are the standard way data is passed to CGI scripts during a GET request.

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

**Server Side Scripts Examples:**
  - Authentication
  - Process payments
  - Database Queries & Search Filtering
  - File Uploads & Image Processing
  - Sending Automated Emails (like forgot password, webserver connects with email server)


**CGI - (Common Gateway Interface)**
is an interface protocol (a set of rules, RFC 3875) that allows your C++ web server to 
  - run an executable file (a script)
  - generate a dynamic HTTP response that gets send to user
CGI is just one way a web server can execute server-side code. Other modern alternatives to CGI include\
FastCGI, WSGI (for Python), Rack (for Ruby), or embedded script modules (like Apache's mod_php).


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
