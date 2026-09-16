# The Event Loop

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
