
---
## **HTTP: Network Protocol**

**HTTP doesn't care ***WHAT*** file type it transfers—it can ship HTML, JPEGs, JSON, PDFs, or MP3s.**\
**HTTP defines ***HOW*** those files are transfered!**

**How does my browser know which HTTP Standard my server has?**

> **Unencrypted:** Assume User types in [http://..] 

The browser doesn't know what protocol version the server supports yet, it starts conservatively.
1. Browser opens just 1 TCP socket and sends the first request using the HTTP/1.1 standard:\
    GET /index.html HTTP/1.1\
    Host: example.com
2. The server receives that request and sends back its **response header**:\
    HTTP/1.1 200 OK\
    Content-Type: text/html\
    ...
3. The moment the browser reads "HTTP/1.1" in that first line of the response, the capability is confirmed. The browser now knows two critical facts:
    - The server supports HTTP/1.1.
    - The server will keep Socket #1 open (keep-alive) after sending index.html.
4. If the server had answered Socket #1 with HTTP/1.0 200 OK, the browser would realize persistent connections aren't supported by default. Browser would open short-lived sockets that close immediately after each file finishes downloading.

> **Encrypted:** If User type in [http**s**://..]


**Does it make a difference coding Webserver for different HTTP Standards?**\
Yes, a massive difference. Writing a bare-bones HTTP/1.0 server requires basic socket string parsing, whereas HTTP/1.1 introduces strict requirements that fundamentally change how you handle sockets and formatting.

### **HTTP/1.0 - One Socket per file**  
> **Short-Lived Connections**
In HTTP/1.0, every request requires a brand-new TCP connection, which is closed immediately after the server responds.

**Client Eventloop:**
1. `accept()` client socket.
2. Read the request string.
3. Send the response string.
4. Immediately call `close(client_socket)`.

### **HTTP/1.1 Server Logic - 6 Sockets per domain** 
>**Persistent Connections**
HTTP/1.1 introduces persistent connections by default, allowing multiple requests and responses to be sent over a single TCP socket.

1. Your browser opens Socket 1 and fetches index.html (Connection stays open "Keep-Alive")
2. Browser parses first .html file and sees many more files to need be requested.
3. Web Browser opens up to **6 parallel TCP connections** per domain—acting like 6 lanes on a highway.
4. They download files 1 through 6, then immediately reuse those same 6 sockets to fetch files 7 through 12, and so on, until all 30 images are loaded.

**Client Eventloop:**
1. `accept()` client socket.
2. **Loop:**
   * Read the request.
   * Process and send the response.
3. Keep the socket open and wait for the next request on the same socket.
4. Close the connection only when a timeout occurs or the client explicitly sends `Connection: close`.

## HTTP/2 Server Logic (Multiplexed Streams)
HTTP/2 takes persistent connections a step further. Instead of processing requests sequentially, HTTP/2 multiplexes multiple requests and responses concurrently over a **single TCP connection == 1 Socket** using binary frames.

1. Perform **TLS Handshake** (negotiates HTTP/2 via ALPN).
2. `accept()` client socket and establish a single TCP connection.
3. Open a **Frame Parser Engine** over the socket.
4. **Loop concurrently:**
   * Receive binary frames (headers, data, control settings).
   * Reassemble frames into logical streams (each stream ID represents an individual request/response pair).
   * Process multiple requests in parallel without waiting for prior requests to finish (prevents Head-of-Line blocking).
   * Interleave and send back binary frames for different streams over the same connection.
5. Close the socket when the client sends a `GOAWAY` frame, on connection timeout, or on connection error.

**How a Browser Decides Which HTTP Version to Use?**
Everyting starts with the Browser.\
When connecting via **https://**, negotiation happens during the **TLS handshake** using an extension called ALPN (Application-Layer Protocol Negotiation):

When connecting via plain http://



---
## **HTML: A document format**