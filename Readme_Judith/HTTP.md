
---
## **HTTP: Network Protocol**
HTTP (Hypertext Transfer Protocol) is the web's default Network Protocol.\
HTTP is no invisible force built into the OS or the network cable. It is just an agreed-upon text format documented in RFC standards.
It follows a strict Request–Response (Client–Server) pattern:\
    - The client requests a specific resource (HTML/JPEGs/JSON/PDF/...)\
    - The server returns it along with instructions on ***how*** to handle it.\
-> **HTTP defines ***HOW*** files are transfered!**

**Why do I need to know about HTTP for my webserv project?**\
Web browsers are built explicitly around HTTP engines (Browsers have HTTP parsing code). They only know how to render HTML, execute JavaScript, parse CSS, and fetch sub-resources (like images) based on the **HTTP Response Header** from the Webserver.\
-> Your C++ webserver doesn't magically "know" what HTTP is — YOU teach it what HTTP is by writing code that parses and constructs raw text according to the HTTP specification.

---

### **HTTP HEADERS**
1. **HTTP Request Header**
When you type a URL like http://example.com/index.html into your browser, the browser opens a TCP socket to your Weberver and sends a Client Request Header (raw text).
The Client Request Header tells your C++ server who it is and how it wants the response prepared:


```
>>HTTP Request Header<<

GET /index.html HTTP/1.1                        |   Request Line (Verb, Path, Protocol)               
Host: example.com                               |   "I'm looking for this specific domain."
User-Agent: Mozilla/5.0 (Macintosh; Intel...)   |   "I am a Chrome browser on macOS."
Accept: text/html,application/xhtml+xml         |   "Send me HTML data(no raw text, img or JSON)
Accept-Encoding: gzip, deflate                  |   "My browser understands gzip compression."
....
```

Your WebServer gets the HTTP Request Header as a char* buffer when reading from the ClientSocket.\
It needs to be parsed correctly.
```
C++
char buffer[2048];
int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
```


2. **HTTP Response Header**\
Before sending the requested content (the response body) back to the Client, the webserver adds an **HTTP Response Header** block.\
This tells the browser whether the request succeeded, what type of content is being returned, and how to cache or render it.

**HTTP Response Header:**
```
HTTP/1.1 200 OK                         |   Status Line (Protocol, Status Code, Reason)
Server: MyCustomCppServer/1.0           |   "Identifies the software running on the server."
Date: Sat, 01 Aug 2026 15:24:00 GMT     |   "Timestamp of when the response was generated."
Content-Type: text/html; charset=UTF-8  |   "The payload is HTML text encoded in UTF-8."
Content-Length: 452                     |   "The body payload is exactly 452 bytes long."
Cache-Control: max-age=3600             |   "Browser can cache this file locally for 1 hour."
Connection: keep-alive                  |   "Socket stays open for future requests."

                                        |   Empty Line (\r\n\r\n) marking end of headers
<!DOCTYPE html><html>...</html>         |   Response Body (The actual HTML payload)
```
**In Code:**\
**How do I send my HTTP Response Header & Body back to the client?**\
In your C++ server, you format the HTTP response (HTTP Response Header & Response Body) into a single contiguous memory buffer with proper CRLF (\r\n) line endings, and transmit it back down the TCP socket using send().

> `ssize_t send(int socket, const void *buffer, size_t length, int flags);`

\
**How do I send data to a client via send() that is not text?**\
To send non-text files (such as images, PDFs, zip archives, or audio) over a socket in C++, you must handle the file payload as raw binary data (unsigned char or uint8_t) instead of a text string (std::string).
To make your webserv compliant without writing separate code paths for text and binary:
**Treat EVERYTHING as Raw Bytes:** In your file reader and response builder, use std::vector<char> or a raw buffer (char* / uint8_t*) for response bodies—even for HTML files.\
HTML is just ASCII bytes, so binary buffers handle text perfectly, but text strings fail on binary.

\
**How do I send large files?**\
The browser doesn't know or care whether you called send() once for 100,000 bytes or called send() 100 times for 1,000 bytes each.\
Bytes pushed into the socket pipe simply flow down the wire and arrive on the other side in the exact order you sent them.

\
**How does the Browser know I am finished sending bytes?**\
It relies on the **Content-Length** defined in you HTTP Response header you sent in your very first send()
The instant the browser's total received byte counter hits the Content-Length value, it knows the HTTP response is complete, stops listening for that request, and starts rendering the page or saving the file!


### **Code Example of sending HTTP Response:**
**Sending HTTP Response Header and sending Response body(the content) in Chunks:**

```
// Read a file chunk-by-chunk and sends each chunk directly to clientSocket

bool sendFileInChunks(int clientSocket, const std::string& filePath) {
    // 1. Open the file in read-only mode using POSIX open()
    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd < 0) {
        return false; // File open failed (404)
    }

    char buffer[4096]; // 4 KB read bucket
    ssize_t bytesRead = 0;

    // 2. Loop read() until hit EOF (returns 0) or error (returns -1)
    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        
        // --- SEND EACH CHUNK IMMEDIATELY ---
        ssize_t bytesSent = send(clientSocket, buffer, bytesRead, 0);

        if (bytesSent < 0) {
            // Socket write failed (e.g., client closed the connection/browser tab)
            close(fd);
            return false;
        }
        
        // (Optional check: in non-blocking mode, if bytesSent < bytesRead, 
        // you would handle partial sends here)
    }

    // 3. Close the file descriptor after all chunks are read and sent
    close(fd);

    return (bytesRead == 0); // Returns true if read cleanly reached EOF
}

// Creating and sending Response Header first

void handleFileRequest(int clientSocket, const std::string& filePath, size_t fileSize) {
    // 1. Build and send HTTP Header FIRST
    std::string headerStr = 
        "HTTP/1.1 200 OK\r\n"
        "Server: Webserv/1.0\r\n"
        "Content-Type: image/png\r\n"
        "Content-Length: " + intToString(fileSize) + "\r\n"
        "Connection: keep-alive\r\n"
        "\r\n";

    // Send the headers string
    send(clientSocket, headerStr.c_str(), headerStr.size(), 0);

    // 2. Send the file body chunk-by-chunk using your updated function
    sendFileInChunks(clientSocket, filePath);
}
```
---


### **How does my browser know which HTTP Standard my server has?**
The browser doesn't know in advance—it negotiates with the server during the very first connection attempt.
How that negotiation works depends on whether the connection is Unencrypted (http://) or Encrypted (https://).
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
Because TLS encryption happens before any HTTP protocol headers are exchanged, the browser and server can negotiate the highest supported protocol version during the TLS handshake itself using ALPN (Application-Layer Protocol Negotiation).

---

### **Does it make a difference coding Webserver for different HTTP Standards?**
Yes, a massive difference. Writing a bare-bones HTTP/1.0 server requires basic socket string parsing, whereas HTTP/1.1 introduces strict requirements that fundamentally change how you handle sockets and formatting.

---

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