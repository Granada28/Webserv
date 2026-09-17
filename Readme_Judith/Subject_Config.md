# What does the Subject say about Config File?

**• Define all the interface:port pairs on which your server will listen to (defining multiple websites served by your program**\
Listen on multiple IP/port pairs: Your webserver should be able to bind to specific interface:port combinations (e.g., 127.0.0.1:8080) to host and serve multiple websites simultaneously.

Purpose: Defines the IP address and port combinations where the server listens for incoming TCP socket connections. This enables Virtual Hosting, allowing a single webserv process to serve multiple distinct websites based on port or domain bindings.

Technical Explanation: Your C++ server initializes socket file descriptors using socket(), binds them to specified IP/port combinations via bind(), and registers them with an I/O multiplexing event loop (epoll(),). When an HTTP request arrives, the server inspects the socket port and the HTTP Host header to route the request to the matching server block configuration.

❓❓❓ **How does my webserver know which server block to pick in case i host multiple websites?**
When two or more server blocks listen on the same port (for example, listen 80;), the web server cannot use the port number alone to route traffic. Instead, it uses additional information in the HTTP request to decide which block handles it:
The **HTTP Host Header**: The server reads the `Host: example.com` header sent by the client browser and matches it against the domain name configured inside the server blocks.
Only, then enviroment variables for the HTTP Request get set up.





**• Set up default error pages.**\
Serve custom error pages: Your webserver should be able to catch HTTP error status codes (like 404 or 500) and return user-defined custom HTML error files instead of default text.

**• Set the maximum allowed size for client request bodies.**\
Limit client request body sizes: Your webserver should be able to enforce a maximum payload size (client_max_body_size) and reject requests that exceed this limit with a 413 Payload Too Large status.

Purpose: Protects the server against Denial of Service (DoS) attacks and resource exhaustion caused by clients attempting to upload excessively large payloads.

Technical Explanation: During request header parsing, the server checks the Content-Length header (or tracks accumulated byte size for Transfer-Encoding: chunked). If the body size exceeds the configured limit, webserv immediately halts body reading and responds with 413 Payload Too Large, closing or resetting the connection without processing further input.

**• Specify rules or configurations on a URL/route (no regex required here), for a website, among the following:**\

◦ List of accepted HTTP methods for the route.\
The Webserver in general must be able to support at least the GET, POST, and DELETE methods.\
`allow_methods`

◦ HTTP redirection.\
`return / redirect`
When a request matches a location containing a redirect directive, webserv bypasses local file lookups, constructs an HTTP redirection response (such as 301 Moved Permanently or 302 Found), sets the Location: <new_url> header, and immediately flushes the response to the client.

◦ Directory where the requested file should be located(e.g., if URL /kapouet
`root`
is rooted to /tmp/www, URL /kapouet/pouic/toto/pouet will search for
/tmp/www/pouic/toto/pouet).\
Path resolution joins the configured root path directly to the URI path (root + URI).

◦ Enabling or disabling directory listing.\
`autoindex`
Purpose: Toggles dynamic generation of an HTML directory index when a client requests a URI that points to a directory rather than a specific file.\
Technical Explanation: If the requested path resolves to a directory and no valid default index file exists:
	- `autoindex on`: webserv opens the directory using opendir()/readdir(), reads the file list from disk, dynamically constructs an HTML table containing links to those files, and sends it back with Content-Type: text/html.
	- `autoindex off`: webserv denies access and returns 403 Forbidden.

◦ Default file to serve when the requested resource is a directory.\
`index`
specifies the default filename to look for and serve when a client requests a directory path ending with a trailing slash (/).

◦ Uploading files from the clients to the server is authorized, and storage location
is provided.\
`upload_store`

----

### **◦ Execution of CGI, based on file extension (for example .php). Here are some specific remarks regarding CGIs:**

∗ Do you wonder what a CGI is?

**∗ Have a careful look at the environment variables involved in the web server-CGI communication. The full request and arguments provided by the client must be available to the CGI.**\
Per RFC 3875, the CGI process requires specific environment variables constructed from the client's HTTP request header and server state. The table below outlines the minimal required environment map provided to execve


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


**∗ Just remember that, for chunked requests, your server needs to un-chunk them, the CGI will expect EOF as the end of the body.**\
- CGI requires pre-unchunking because of a structural limitation in its 1990s protocol design: the CONTENT_LENGTH environment variable. Under RFC 3875, a CGI script determines how many bytes to read from stdin by checking CONTENT_LENGTH. If that variable is missing, many CGI runtime wrappers panic or stall.

- So the server has to decode all chunks (un-chunk) to calculate the final byte count while buffering the Payload before invoking it as one into the script.

- Chunk Decoding: webserv parses and strips all chunk length headers, hex prefixes, and trailing CRLFs prior to forwarding to CGI.

- Stream Delivery: The fully un-chunked body is written to the CGI stdin pipe.

- EOF Signal: Once the final chunk (0\r\n\r\n) is read and written, webserv closes the write end of the input pipe (close(parent_out[1])), signaling EOF to the child script.


∗ The same applies to the output of the CGI. If no content_length is
returned from the CGI, EOF will mark the end of the returned data.


∗ The CGI should be run in the correct directory for relative path file access.


∗ Your server should support at least one CGI (php-CGI, Python, and so
forth).