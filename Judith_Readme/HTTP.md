
---
## **HTTP: Network Protocol**
HTTP (Hypertext Transfer Protocol) is the web's default Network Protocol.\
HTTP is an agreed-upon text format documented in RFC standards.\
It follows a strict Request–Response (Client–Server) pattern:\
    - The client requests a specific resource (HTML/JPEGs/JSON/PDF/...)\
    - The server returns it along with instructions on ***how*** to handle it.\
-> **HTTP defines ***HOW*** files are transfered!**

**Why do I need to know about HTTP for my webserv project?**\
Web browsers are built explicitly around HTTP engines (Browsers have HTTP parsing code). They only know how to render HTML, execute JavaScript, parse CSS, and fetch sub-resources (like images) based on the **HTTP Response Header** from the Webserver.\
-> Your C++ webserver doesn't magically "know" what HTTP is — YOU teach it what HTTP is by writing code that parses and constructs raw text according to the HTTP specification

---

### **HTTP HEADERS**

### **HTTP Request Header**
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
**Receicing an HTTP Request**\
Your WebServer gets the HTTP Request Header as a **void\* buf** when reading (recv()) from the ClientSocket.\
It needs to be **parsed** correctly.

> `ssize_t recv(size_t size; int sockfd, void buf[size], size_t size, int flags);`

```
C++ Pseudo
char buffer[2048];
int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
```

**The Payload**\
The Payload is the data that will be send back to the CLient.

### **HTTP Response Header**\
Before sending the requested content (response body/Payload) back to the Client, every single time\
the webserver adds an **HTTP Response Header** block.\
This tells the browser whether the request succeeded, what type of content is being returned, and how to cache or render it.

```
>>HTTP Response Header<<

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
In your C++ server, you format the HTTP response (HTTP Response Header & Response Body)\
into a single contiguous memory buffer with proper CRLF (\r\n) line endings, and transmit it back down the TCP socket using send().

> `ssize_t send(int socket, const void *buffer, size_t length, int flags);`

Why `char *`and not `std::string` if Browser expects ASCII text HTTP Header?
Yes, the HTTP Header is always Human readable ASCII text. But the Payload could be binary files.
Binary files (PNG, MP4, PDF) contain 0x00 bytes naturally throughout their payload. 
Reading binary files into std::string corrupts and truncates the file at the very first 0x00 byte.
`char *buffer` does not assign special meaning to 0x00 or any other byte value. 
It tracks length by element count, not by null terminators.

**How is it possible to send an HTTP Response Header (text) combined with data of any format (.img,.mp4)**\
**via char* buffer back to the client?**
To a computer processor or network socket, there is no such thing as "text" or "video" -\
there are only bytes (numbers from 0 to 255, or 0x00 to 0xFF in hex).\
Because a char buffer[] in C++ is just a sequence of raw bytes in RAM,\
it doesn't care what those bytes represent. It can hold ASCII letters in the first 100 bytes and\
video data in the remaining 1,000,000 bytes without any issue.

The HTTP Protocol Agreement\
When a browser opens a TCP socket connection to your server, it sits and listens for incoming bytes.\
The HTTP standard establishes a strict rule for how those bytes must be structured:

+-------------------------------------------------------------------+
|  PHASE 1: HTTP HEADER (ASCII Text)                                |
|  HTTP/1.1 200 OK\r\n                                              |
|  Content-Type: video/mp4\r\n                                      |
|  Content-Length: 15420912\r\n                                     |
|                                                                   |
|  \r\n  <-- CRITICAL SEPARATOR: Empty Line (0x0D 0x0A 0x0D 0x0A)   |
+-------------------------------------------------------------------+
|  PHASE 2: BODY / PAYLOAD (Raw Video Bytes)                        |
|  0x00 0x00 0x00 0x18 0x66 0x74 0x79 0x70 0x6D 0x70 0x34 0x32 ...  |
+-------------------------------------------------------------------+

The browser starts reading the incoming bytes from the top of the buffer, interpreting them strictly as ASCII text.\
It keeps reading until it hits the sequence \r\n\r\n, which marks the end of the HTTP headers.
The following Body gets intepretated according to the information of the Content Type given in the HTTP Header.

\
**How do I format my std::string HTTP Response Header to fit into char *buffer?**\
HTTP headers must be formatted as ASCII text strings. 
Any numbers (like status codes or `Content-Length`) must be converted to text using `std::to_string()`.

Example: Serving an image file (logo.png) that is 4200 bytes large.
```
int fileSize = 4200; // Integer variable on your server

// You MUST convert fileSize to text inside the HTTP Header!
std::string header = "HTTP/1.1 200 OK\r\n"
                     "Content-Type: image/png\r\n"
                     "Content-Length: " + std::to_string(fileSize) + "\r\n\r\n"
                     "...";
```    

Once your HTTP header is constructed as a std::string, you have two standard ways to put it\
into a buffer depending on your buffer type:

**Sending the Response**
The Industry Standard Solution: Fixed Buffer + Chunked Streaming\
High-performance C++ servers (like Nginx) combine the speed of fixed-size stack buffers (eg. 32kb or 64kb)\
with the ability to handle files of any size by streaming data in chunks.


```  

// 1. Send the HTTP header first
std::string header = "HTTP/1.1 200 OK\r\n"
                     "Content-Type: image/png\r\n"
                     "Content-Length: " + std::to_string(fileStat.fileSize) + "\r\n\r\n";
send(clientSocket, header.data(), header.size(), 0);



// 2. Stream the file in 64 KB chunks
char buffer[65536];     //fast, stack allocated buffer
std::ifstream file("large_image.png", std::ios::binary);

while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
    send(clientSocket, buffer, bytesRead, 0);       //see below for more info, this is pseudo code
}
```  

**What happens when i send in Chunks?**
When you call `send()`, you aren't actually pushing bytes directly across the internet to the client.
Instead, you are copying bytes from your C++ buffer into the operating system's **kernel buffer (the **TCP send queue**).
The OS network stack then takes over to transmit those bytes out of the network card.\

**When Kernel buffer if full on Non-Blocking Sockets:**
`send()` on a non-blocking socket only promises to accept what the kernel buffer can currently fit.
If the kernel buffer only has space for 16,384 bytes when you ask `send()` to write 65,536 bytes,\
the OS returns immediately with send() = 16384 instead of waiting. 
If loop proceeds to the next iteration and overwrites buffer with the next chunk from disk.\
--> 48 KB of file data is skipped and permanently **lost!**
-->Solution: By tracking totalSentThisChunk, you can retry sending the remaining bytes from the exact offset where `send()` stopped.

```  
ssize_t bytesSentThisChunk = 0;
while (bytesSentThisChunk < bytesRead) {
    // Send starting from (buffer + bytesSentThisChunk) for remaining length
    ssize_t ret = send(clientSocket, 
                       buffer + bytesSentThisChunk, 
                       bytesRead - bytesSentThisChunk, 
                       0);
    
    if (ret < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // Kernel buffer full: wait for socket to become writeable again via poll/kqueue
            continue; 
        }
        break; // Real error or disconnect
    }
    
    bytesSentThisChunk += ret; // Shift offset by amount accepted by OS
}
```  

**Data truncation (mismatched byte count) and hung sockets (slowloris or dead clients).**
totalSent != Content-Length?\
-> Force closing the socket: close(clientSocket);\
Something Takes Too Much Time?\
-> enforce Socket Timeouts: 
```  
    //Reset timer everytime send() returns
    Client.lastActivityTime = time(NULL);
    //inside main loop
    time_t currentTime = time(NULL);

    if (currentTime - client.lastActivityTime > 10) { // 10 second inactivity limit
        close(client.socketFd);// Client timed out -> disconnect and cleanup
    }

```

**How do I send large files?**\
The browser doesn't know or care whether you called send() once for 100,000 bytes or called send() 100 times for 1,000 bytes each.\
Bytes pushed into the socket pipe simply flow down the wire and arrive on the other side in the exact order you sent them.
\

**How does the Browser know I am sending a video, if i send everything in bytes?**
**reinterpret_cast<char*>(&data)**
The browser only knows how to interpret those bytes because of agreed-upon standards, headers, and encoding rules.

**How does the Browser know I am finished sending bytes?**\
It relies on the **Content-Length** defined in you HTTP Response header you sent in your very first send()
The instant the browser's total received byte counter hits the Content-Length value, it knows the HTTP response is complete,\
stops listening for that request, and starts rendering the page or saving the file!

**How do i get the content lenght of myPayload?**
The C library function stat() reads file metadata directly from the file system without opening or moving file pointers.\
It takes zero CPU time to scan through the file. In a web server project, stat() is one of your most versatile tools.
When you call stat() in C/C++, the kernel populates a struct stat structure filled with metadata about the file on disk.

```
struct stat fileStat;
if (stat("large_image.png", &fileStat) == 0) {
    off_t fileSize = fileStat.st_size; // Total file size in bytes!
}

```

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

> **Encrypted:**\
If User type in [http**s**://..],
Because TLS encryption happens before any HTTP protocol headers are exchanged, the browser and server can negotiate the highest supported HTTP protocol version during the TLS handshake itself using ALPN (Application-Layer Protocol Negotiation).

---

### **Does it make a difference coding Webserver for different HTTP Standards?**
Yes, a massive difference. Writing a HTTP/1.0 server requires basic socket string parsing, whereas HTTP/1.1 introduces strict requirements that fundamentally change how you handle socket lifetime and HTTP formatting.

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
3. Web Browser opens up to **6 parallel TCP connections** per domain — acting like 6 lanes on a highway.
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


---



......

If you used reinterpret_cast<char*> on fileSize here instead of to_string()\
the HTTP header would corrupt, and the browser wouldn't download the image.
Example
int data = 42;  //Stores as a 4-byte integer in RAM 0x2A 0x00 0x00 0x00

Szenario 1
```                                                              |
  send(...,reinterpret_cast<char*>(&data),...); //sends binary 0x2A 0x00 0x00 0x00
  Browser sees raw memory:           -->   Renders '*' (junk / asterisk)
```

Szenario 2
```
  std::string strData = std::to_string(data);   //Convert to ASCII Bytes '4' and '2'  (0x34 0x32)
  reinterpret_cast<char*>(&strData); 
  Browser sees text characters -->   Renders "42"  
```
