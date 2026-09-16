# GET

By HTTP specification , a GET request is defined to retrieve data identified by the Request-URI.\
Because the server isn't expected to read a body, any parameters controlling what to fetch (like search terms or page numbers) must live directly in the URL (?page=2&sort=asc). A GET Request has no body!


# POST

By HTTP specification, a POST request is defined to send data to the server to be processed, stored, or used to trigger an action. The data is stored in the Request Body.



# Full Example Get Request

```
GET /products/shoes?category=running&sort=price_asc HTTP/1.1    //The Request Line.
Host: store.example.com:8080
User-Agent: Mozilla/5.0 (X11; Linux x86_64; rv:120.0) Gecko/20100101 Firefox/120.0
Accept: text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8
Accept-Language: en-US,en;q=0.5
Accept-Encoding: gzip, deflate, br
Connection: keep-alive
Upgrade-Insecure-Requests: 1
Sec-Fetch-Dest: document
Sec-Fetch-Mode: navigate
Sec-Fetch-Site: none
Sec-Fetch-User: ?1
Cookie: session_id=xyz987456; theme=dark

```

(Note the final empty line \r\n\r\n right after the last header—this signals the complete end of the request because a GET request has no body).\

Host: The domain and optional port. Mandatory. Match correct server_name; return "400 Bad Request" if missing.\

User-Agent: The browser/client software details.Ignore\
Accept-Encoding: Ignore. The 42 subject does not require you to implement gzip, deflate, or brotli compression.\
Accept: Ignore. You do not need to perform complex content negotiation (e.g., choosing whether to serve an image as .webp or .png based on the header). You simply check the file extension requested on disk and set the appropriate Content-Type on the response based on your MIME types configuration.\
User-Agent: Ignore. You do not need to adapt your responses for mobile vs. desktop browsers.\
Connection: keep-alive: Tells the server to leave the TCP socket open for subsequent requests instead of closing it immediately. Essential. Manage client socket lifecycle (keep-alive vs close).\
Cookie: Previously stored session/tracking data the client is sending back to the server.Essential for cookies/sessions(bonus).\


## Understanding the Host Header

**Format:**\
&emsp;&emsp;**Host: uri-host[":"port]**\

**uri-host?**\
The hostname extracted from the URL the user requested. It can be:
- A registered domain name (example.com)
- A local hostname (localhost)
- IP Address (127.0.0.1, 192.168.1.50)


**The port is optional**, only in case user types it in specifically.\
Otherwise RFC standard 80 for http or 443 for https

**Virtual Host Routing**
The Host header exists because multiple different websites can live on the same server (=same IP address) and share the  same port.
When a request arrives, your server must decide: Which server block's rules.\
That decision process is called Virtual Host Routing.\
It tries to find the exact match (uri-host to match server_name).\
Rare case:
If no exact match was found (e.g. because a User typed in the IP Address of the server http://192.168.1.50/index.html)
- Host: 192.168.1.50
- no server_name matches 192.168.1.50
- to mimic NGINX behavior the server automatically picks the first server block declared for that port in your config file\

Example of two websites hosted on one server, that have same listening port.

```
server {
    listen 80;
    server_name siteA.com;
    root /var/www/cats;
}

server {
    listen 80;
    server_name siteB.com;
    root /var/www/tech;
}
```

User types: http://siteA.com/index.html
- Through DNS lookup, the Browser finds IP Address of siteA
- Browser knows its port 80 because its RFC standard for http://.
- Browser connects to  198.51.100.1:80
- Browser sends following HTTP Request to port 80 of the Server

```
GET /index.html HTTP/1.1
Host: siteA.com
```
- **Problem** without Host Header: How does your server know whether to serve /index.html from the cat blog or the tech store? Both belong to that IP and port. The path /index.html exists in both places.
- **Solution: The Host Header** (Host: siteA.com). HTTP/1.1 made the Host header strictly mandatory. The browser automatically includes the domain name the user typed. Now, your C++ parser looks at the Host value and matches it against the server_name directives in your configuration file.

(If User types http://siteA.com:8080/index.html, Browser will connect to given port: 198.51.100.1:8080)




## Full Example POST Request

```
POST /cgi-bin/register.php HTTP/1.1
Host: localhost:8080
Content-Type: application/x-www-form-urlencoded
Content-Length: 32

username=42student&role=engineer
```