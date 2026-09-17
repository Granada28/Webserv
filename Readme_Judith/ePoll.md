# The Event Loop

In a non-blocking system, write() returning -1 does not always mean a fatal error.\
When a file descriptor is configured with O_NONBLOCK, -1 simply means: \
"I cannot complete this operation right now without pausing the entire process, so I am returning immediately."

Every pipe has a kernel buffer (64 KB). When you push data faster than the CGI script reads it, that buffer fills to capacity.
- Blocking mode (default): write() puts your entire process to sleep until the child consumes enough bytes to make room. In webserv, this breaks the project requirement because all other clients freeze.

- Non-blocking mode (O_NONBLOCK): Instead of freezing, the kernel immediately returns -1 and sets errno to EAGAIN (or EWOULDBLOCK, which share the same value on Linux). This literally means: "Try again later."

epoll wait for writing to child pipe:
0. I have registeresd the parent pipe write end for epollOUT.
1. epoll_wait() notifies you that the pipe is writable (EPOLLOUT).
2. You call write(pipe_fd, buffer + offset, remaining_bytes).
3. The kernel writes 16 KB, but the 64 KB buffer is now 100% full.
4. On the very next write() attempt, write() returns -1 with errno = EAGAIN.
5. You DO NOT terminate the connection. You:
     - Save your progress (e.g., offset += 16384).
     - Return to your main loop (do NOT close the FD).
6. Your server continues servicing other clients.
7. The CGI child reads data, freeing up space in the pipe buffer.
8. The kernel detects free space and causes epoll_wait() to fire EPOLLOUT again.
9. You resume writing from where you left off.

**Do you register socket FDs differently than pipe FDs?**\
From the Linux kernel’s perspective: **No**
- Both sockets and pipes are file descriptors that support epoll.\
- You register both using epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev).\

From your application logic's perspective: **Yes, significantly**
- You must track and handle their event types, lifetimes, and states differently.

**Client sockets** alternate between read and write states:\
Client sockets typically enter epoll listening for EPOLLIN to ingest HTTP requests.\
Once an entire request is parsed and the response is ready, you modify the socket using epoll_ctl(..., EPOLL_CTL_MOD, ...)\
to listen for EPOLLOUT so you can flush your write buffer.

**Pipes are unidirectional and temporary:**\
 Unlike a full-duplex socket, a pipe only ever flows in one direction.\
 You register the pipe leading to the child process's standard input exclusively for EPOLLOUT to feed the request body,\
 and you register the pipe from standard output exclusively for EPOLLIN to capture the generated response.
 - Writing to a CGI pipe has a distinct endpoint: \
    You write chunks of the client's request body into the CGI input pipe as EPOLLOUT fires.\
    As soon as all request body data has been written, you close that write pipe so the CGI child process receives an end-of-file indicator on its standard input.
- reading from a CGI pipe signals completion, not failure:\
    When read() on the CGI output pipe returns zero or fires EPOLLHUP, this does not indicate an error; it signifies that the CGI script has finished execution. At that point, you remove the pipe from epoll, close it, reap the child process with waitpid(), and switch the associated client socket to EPOLLOUT to deliver the final response.

How Do I receive HTTP Requests and send answers without blocking my Server? 

> You first set up your listening Socket:

    // 1. Create Socket
    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    
    // 2. Set socket to NON-BLOCKING mode (Crucial for webserv!)
    fcntl(serverFd, F_SETFL, O_NONBLOCK);

    // Bind and listen setup...
    sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    bind(serverFd, (struct sockaddr*)&address, sizeof(address));
    listen(serverFd, 128);

> You then create an epoll Instance

    // 3. Create the epoll instance
    int epollFd = epoll_create(1);

    // 4. REGISTER SERVER FD WITH EPOLLIN *BEFORE* THE LOOP!
    struct epoll_event ev;
    ev.events = EPOLLIN;   // Monitor for new incoming TCP connections
    ev.data.fd = serverFd;  // Attach the server socket FD
    
    // Add serverFd to epoll's Red-Black tree
    epoll_ctl(epollFd, EPOLL_CTL_ADD, serverFd, &ev);

---

## epoll

While poll() forces the operating system kernel to scan through your entire list of sockets every single time you call it, `epoll` maintains a persistent data structure inside the Linux kernel. It notifies you only about the exact sockets that had events occur, completely eliminating O(***N***) CPU overhead.

> `epoll_wait()`\
It is the function that puts your server thread to sleep while waiting for network activity.\
**When do you call it?:**\
At the start of every iteration of your while(true) event loop, after you have registered your listening socket (and potentially any existing client sockets) using epoll_ctl().


// 1. Setup pollfd array
> std::vector<struct pollfd> pollFds;


```
[ Waiting for Request ] ───> pfd.events = POLLIN  (poll sleeps safely on clientfd)
             │
   (Request Arrives & File Opened)
             │
             ▼
[ Streaming File Chunks ] ──> pfd.events = POLLOUT (sends chunks via POLLOUT)
             │
    (File EOF Reached!)
             │
             ▼
[ Transfer Complete ] ───> pfd.events = POLLIN  (Disable POLLOUT so CPU doesn't spin!)
```


// When a client sends a request, you monitor for INCOMING data:
> struct pollfd pfd;\
pfd.fd = clientSocket;\
pfd.events = POLLIN;    // Waiting for HTTP request\
pollFds.push_back(pfd);\
