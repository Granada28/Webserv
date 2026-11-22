
# HTML

**HTML is the document format that structures the content on your web page.**

❓❓❓ **Why do I need to know about HTML for my webserv project?**\
**❗ For HTTP parsing, debugging and testing**\
Understanding HTML is about knowing how to parse the HTTP Request and respect cases like\
\- empty HTTP Request Bodys\
\- URL-Encoded Query Strings [http://example.com/search?query=c%2B%2B+web+server&sort=newest]\
\- Encoded Characters (from inputs containing spaces or special symbols like + and %20)\

You need to write HTML files for testing, its necessary for defending the project.\
\- **Links** (`<a>`) to test GET requests and 404 error pages.\
\- **Forms** (`<form>`) with different **methods** (GET, POST) to test form submission.\
\- **File upload forms** (`<form enctype="multipart/form-data">`) to test uploading files to your server.\
\- Error Pages: When a requested page isn't found, your server must construct and send a raw HTML response.\

**HTML:** `<form method="POST">`\
=> **HTTP:** Generates a POST request with a request body.\
**HTML:** `<form method="GET">`\
=> **HTTP:** Appends inputs as a query string in the URI (/search?q=test).\
**HTML:** `<input type="file" name="doc">`\
=> **HTTP:** Wraps the request body in multipart/form-data boundary markers.

Content of this Readme:\
Core concepts of web browser parsing, document trees, and resource loading behaviors (**CSS**, **DOM**, **CSSOM**, and **Blocking vs. Non-Blocking execution**).

---

## 📑 Table of Contents
1. [Parsing an HTML](#1-parsing-an-HTML)
  * [1.1 The DOM](#11-DOM)
  * [1.2 CSSOM](#12-CSSOM)
  * [1.3 CSS](#13-CSS)
  * [1.4 Scripts](#14-Scripts)
  * [1.5 Images](#15-Images)
  * [1.6 Fonts](#16-Fonts)
2. [Blocking vs. Non-Blocking Behaviors](#2-blocking-vs-non-blocking-behaviors)


---

## 1. **Parsing an HTML**

The **Critical Rendering Path (CRP)** is the sequence of steps the browser performs to convert HTML, CSS, and JavaScript into pixels on the screen.

**The Entry Point**
When a browser requests a website URL (e.g., https://example.com), the web server responds by delivering an initial HTML file—typically `index.html`.\
What happens: The moment the browser receives the raw HTML text, it starts parsing top-to-bottom. Every HTML tag (<...>) is instantly turned into a node on the DOM tree.

### 1.1 **DOM** 
Represents the structure and content of your page. The Browsers HTML parser encounters the contents of the page(`<html>`, `<body>`, `<div>`, `<img>`, `<script>`, ...) and converts them into a tree structure of DOM nodes.
A `<script>`tag can stop the HTML parser from reading subsequent lines of HTML code until they are executed.
### 1.2 **CSSOM** (Render Blocking)
Render Blocking
Represents the visual styles of your page. The Browser refuses to draw (paint) any pixels onto your screen until the CSSOM (all CSS rules, tree nodes) is complete to avoid showing unstyled content.

### 1.3 **CSS:** (Cascading Style Sheets)\
CSS is the stylesheet language used to style the visual presentation of the content of an HTML document (colors, layouts, fonts, animations).\
The three ways to apply CSS to an HTML document are 
- **External** (linked .css files)
- **Internal** (\<style\> tag)
- **Inline**(style="" attribute).


>**External**\
Also known as External Stylesheets, **linked .css files** are standalone text files containing your styling rules that live completely separate from your HTML file.\
Instead of writing design rules directly inside your HTML, you store them in a .css file (e.g., styles.css) and link it to your HTML document using a single tag in the <head> section.\
Best Used for entire websites and multi-page projects.
```
HTML
<!DOCTYPE html>
<html>
  <head>
    <!-- This links the external CSS file -->
    <link rel="stylesheet" href="styles.css">
  </head>
  <body>
    <h1>Hello World</h1>
  </body>
</html>
```
```
CSS
h1 {
  color: blue;
  font-size: 24px;
}
```
>**Internal CSS (\<style\> Tag)**\
Styles are placed inside a \<style\> tag within the \<head\> of a single HTML document.
Best Used for single-page documents or unique page-specific layouts.
```
<head>
  <style>
    p {
      color: blue;
    }
  </style>
</head>
```
>**Inline CSS (style Attribute)**\
Styles are applied directly onto a single HTML tag using the style attribute.
Highest precedence: Overrides linked and internal styles easily.
```
<p style="color: blue; font-size: 16px;">This is a paragraph.</p>
```
</p>

### 1.4 **Scripts**
Scripts add interactivity, handle forms, or run analytics.\
**What your browser does with a script while parsing the HTML is completely separate from what your web server does with a script:**

>**Client Side Scripts**\
Client-side scripts (\<script\> tag) execute inside the user's browser during the arrival/parsing of the HTML file sent from the Webserver.\
By default, JavaScript is parser-blocking: when the browser encounters a **\<script\>** tag, it halts HTML parsing, downloads the .js file, executes it, and only then continues parsing the remaining HTML. To prevent scripts from freezing the page download, devveopers use two main attributes: \<script async\> and \<script defer\>
Executing a JavaScript  means loading (like "compiling") it into the Browsers Ram memory. So that it is ready to use, once the page has loaded. When user interacts with the page, the JavaScript (most common) functions get triggered.
Examples: 
  - Checking password strength
  - verifying email formatting
  - Changing to Dark Theme
  - DropDown Menu
  - Liking A Post, Loading more Comments
  - Saving user preferences locally on their device
  - Handling drag-and-drop file uploads Interface



>**Server-Side Scripts**
The web servers can run their own scripts **before** sending any HTML to the browser.\
It is usually written in Node.js, Python, PHP, Ruby, ... .
It processes User Inpur, interacts with databases, enforces security, and then generates either:
  1. Pure HTML Code:
    - Server Sider Rendering - traditional Web
    - the server does all the assembly work
    - the server sends fully formed HTML text payload over network
  2. Data (JSON): 
    - Client Side rendering - modern Apps
    - Raw data sent to a client-side script (like React or a mobile app) to render on the screen.
    - The client-side script running in your browser receives that JSON object, creates new HTML elements dynamically in memory, and injects them into the DOM
Examples:
  - Authentication
  - Process payments
  - Database Queries & Search Filtering
  - File Uploads & Image Processing
  - Sending Automated Emails (like forgot password, webserver connects with email server)

### 1.5 **Images**
Images provide visual content, but they are completely non-blocking.
When the browser parses an <img> tag, it triggers a background sub-request to download the image file (e.g., .png, .jpg, .webp) from Server and continues reading the HTML immediately.

### 1.6 **Fonts**
Fonts are unique because the browser usually doesn't discover them in the HTML file directly. Instead, the HTML points to a CSS file, and the CSS file contains @font-face rules pointing to font files (e.g., .woff2).

---

## **2. Blocking vs. Non-Blocking Behaviors**

How external resources are loaded directly determines page loading speed and visual responsiveness.
```
                      ┌──> style.css  ──> [ Render-Blocking ]
                      │                                      
HTML Parser ──────────┼──> app.js     ──> [ Parser-Blocking ]
(Reads index.html)    │                                      
                      └──> hero.jpg   ──> [ Non-Blocking ]   
```
🚫 **Render-Blocking**
Prevents the browser from painting pixels to the screen until the resource is completely downloaded and parsed to prevent a FOUC (Flash of Unstyled Content), where unstyled content appears momentarily before jumping into layout.
Primary Example: External Stylesheets (<link rel="stylesheet">).

🚫 **Parser-Blocking**
Definition: Temporarily stops the HTML parser from reading subsequent lines of HTML code.
Primary Example: Standard JavaScript tags (\<script src="app.js"\>\<script\>).
Why: JavaScript can modify the DOM structure at runtime using functions like document.write(). To maintain consistency, the browser halts parsing, fetches the script, executes it, and then resumes HTML parsing.

⚡ **Non-Blocking**\
Definition: Loads asynchronously in the background without halting HTML parsing or delaying initial render.\
Primary Examples: Images & Media: \<img\>, \<video\> load in parallel. Layout text displays even if images are still loading.
Optimized Scripts: Scripts marked with async or defer attributes.

```
<!-- Executes after HTML parsing is complete -->
<script src="app.js" defer></script>

<!-- Downloads in parallel and executes immediately when ready -->
<script src="analytics.js" async></script>


```


*** SENDING A HTTP REQUEST ***

The instant you press Enter in YOUR BROWSERS address bar or click 
a link/submit button, THE BROWSER establishes a TCP connection 
to your server's listening port (e.g., 8080).
This happens before a single byte of HTTP text (like GET /cgi-bin/calc.py) 
is allowed to travel across the network.

In your C++ server loop, your listening socket accepts the connection:
    int client_fd = accept(listen_fd, (struct sockaddr *)&address, &addrlen);

THE BROWSER writes raw ASCII text over the TCP connection:
HTTP
GET /cgi-bin/calc.py?number_input=16 HTTP/1.1
Host: localhost:8080
User-Agent: Mozilla/5.0 ...
Accept: text/html
\r\n


YOUR SERVER calls read() or recv() on client_fd:
    char buffer[4096];                      //After recv() executes, your array buffer contains the exact text sent by the browser.
    memset(buffer, 0, sizeof(buffer));
    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);    // Read raw bytes sent by the browser

YOUR SERVER parses the Target URL/HTTP Request inside string buffer line by line

YOUR SERVER looks at the extracted string path ("/cgi-bin/calc.py"):
    - checks its configuration file (webserv.conf) for location blocks matching /cgi-bin/
    - detects CGI Extension: .py ; .zsh ; ...
    - Trigger CGI Execution: Because it matched a CGI rule, your server 
      does not call open("/cgi-bin/calc.py"). Instead, it passes path and query
      to your CGI handler function, which sets up pipe(), fork(), and execve().
