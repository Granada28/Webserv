
❓❓❓ **What is a URI vs. a URL?**

>URI (Uniform Resource Identifier)\
/images/logo.png 

>URL (Uniform Resource Locator)\
[http://example.com/images/logo.png](http://example.com/images/logo.png)

<br>

❓❓❓ **Can your webserver access local files?**

Yes, absolutely. Your C++ server run as a process on your operating system. Just like any other program, it can read and write files on your local drive using standard C++ file operations (std::ifstream, open(), read()).

When a user requests a file, your server opens that file from your computer's storage, reads its binary contents into memory, and sends those bytes over the TCP socket connection to the browser. 

**But for security reasons, your Webserver should not allow to access files outside the www folder!**

<br>

❓❓❓**Where do you store the webpage files?**

You can store your website files anywhere on your machine, but in standard web server setups (and for your webserv project), you keep them inside a dedicated project directory—often named www, html, or public.

Here is a standard, clean filesystem layout for a C++ webserv project:
```
my_webserv/                   <-- Root directory of your C++ project
├── Makefile
├── webserv.conf              <-- Configuration file
├── src/                      <-- C++ source code (.cpp, .hpp)
│   └── ...
└── www/                      <-- STORE YOUR WEBPAGE FILES HERE
    ├── site1/                <-- Files for your main website
    │   ├── index.html        <-- Main homepage
    │   ├── 404.html          <-- Custom error page
    │   ├── css/
    │   │   └── style.css
    │   └── images/
    │       └── logo.png
    │
    └── cgi-bin/              <-- Executable scripts live here
        ├── calc.py
        └── upload.php
```
<br>

**Config File:**
```
server {
    listen 8080;

    # Default route for general website files
    location / {
        root ./www/site1;
        index index.html;
    }

	# image route
	location /images/ {
    root ./www/site1/media;
	}

    # Route for execution of scripts
    location /cgi-bin/ {
        root ./www/cgi-bin;
		cgi_extension .py .php;
        cgi_pass /usr/bin/python3;
    }
}
```
<br>

❓❓❓**How does my Browser pick a location block?**
Your server knows which location block to pick by running a **Longest Prefix Match** algorithm.

When a HTTP request arrives, your C++ code compares the requested **URI string** against every **location path** in your configuration file and picks the one that matches the longest starting sequence of the URI.
The full path is constructed by appending the requested URI path directly to the location's root directive (root + URI). 

For GET /, the URI is /, so the path becomes ./www/site1/. Because this points to a directory, the server appends the default index file (index.html), resulting in ./www/site1/index.html.
<br>

❓❓❓**Examples of Actual URI Paths Your webserv Must Handle**

**Standard Static File (No Query String)**
\-raw URI: /index.html
\-Path Part: /index.html -> Serve ./www/index.html
\-Query String Part: "" (Empty string).

**Static File with Query String (Cache-Busting / Query Ignored)**
\-raw URI: /style.css?v=1.2
\-Path Part: /style.css -> Serve ./www/style.css 
\-Query String Part: v=1.2 -> Ignore it (since it's a static file, not CGI).

**Directory Request (Autoindex / Index File)**
\-raw URI: /images/
\-Path Part: /images/ -> Look for index.html inside ./www/images/ or generate autoindex HTML if enabled.
\-Query String Part: "" (Empty string).

**CGI with Parameters (GET Request with Query String)**
\-raw URI: /cgi-bin/search.py?query=c++&sort=asc
\-Path Part: /cgi-bin/search.py ->Match this against your location config and execute the script.
\-Query String Part: query=c++&sort=asc -> Set setenv("QUERY_STRING", "query=c++&sort=asc", 1) for CGI.

<br>

❓❓❓ **Root Path in Config file and what they translate to**

Relative Path\
\- `root ./www/site1;` (`root www/site1;` is same but bad practice)\
\- full path (where you are with ./) depends on where you execute your C++ executable from in the terminal (current working directory)

Absolute Path (root /Users/yourname/my_webserv/www/site1;) in config files are not recommended for portability reasons. But it would work no matter where you launch the executable from.


