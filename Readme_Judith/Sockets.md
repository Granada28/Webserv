
# 🌐 C/C++ Network Programming 

---

## A Server has two types of Sockets during its lifetime

1. **The Listening Socket:**
* Created using
	* int `socket`(int domain, int type, int protocol);
		* Returns fd of listening socket
	* int `bind`(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
	* int `listen`(int sockfd, int backlog);
* **Role:** Listens for incoming connection requests. It **never** sends or receives actual payload data (send() / recv()).


2. **The Connection / Client Socket:**
* Automatically created by the kernel and returned when calling accept().
	* int `accept`(int socket, struct sockaddr *restrict address, socklen_t *restrict address_len);
		* Returns Client Socket fd
	* int `connect`(int socket, const struct sockaddr *address, socklen_t address_len);
* **Role:** Handles actual HTTP/data communications with one specific connected client.
* A single socket represents the one TCP connection.
* Think of a socket as the opening of a pipe, and TCP as the pipe itself. 
* Because we use HTML1.1
* Closing this socket terminates the client connection while keeping the **Listening Socket** active for new incoming clients.

```markdown

## 📐 Socket Lifecycle (Client vs. Server)

Server Side                                  Client Side
-----------                                  -----------
socket()   <-- Create endpoint               socket()   <-- Create endpoint
bind()     <-- Assign IP/Port                    |
listen()   <-- Wait for incoming call            |
accept()   <-- Answer call       <======     connect()  <-- Call the server
   |                                             |
recv() / send()     <-- Exchange Data -->    recv() / send()
   |                                             |
close()    <-- Hang up                       close()    <-- Hang up

```

---

## ⚙️ Core Function Blueprint

| Function | Description | Return Value |
| --- | --- | --- |
| **`socket()`** | Requests a new socket file descriptor endpoint from the OS kernel. | File descriptor (`fd`) on success, or `-1` on error |
| **`bind()`** | Attaches the socket to a specific local IP address and port number. (e.g., 127.0.0.1:8080)| `0` on success, or `-1` on error |
| **`listen()`** | Puts the socket into passive mode to wait for incoming connection requests. | `0` on success, or `-1` on error |
| **`connect()`** | *(Client side)* Reaches out to a remote IP address and port to initiate a connection. | `0` on success, or `-1` on error |
| **`accept()`** | *(Server side)* Accepts an incoming connection request and spawns a dedicated socket for client I/O. | Dedicated client `fd` on success, or `-1` on error |
| **`send()` / `recv()**` | Like Read and Write. Transmits and receives data buffers back and forth over an established connection. | Number of bytes transferred, or `-1` on error |
| **`close()`** | Destroys the socket file descriptor and releases the network port back to the OS. | `0` on success, or `-1` on error |

---


## Setting up a Server Socket: `socket()`

The `socket()` system call requests a new socket endpoint from the OS kernel and returns a file descriptor used to refer to the socket in subsequent operations. The server should binds its listening socket to a well-known address (name) so that clients can locate it.

```markdown
#include <sys/socket.h>

int socket(int domain, int type, int protocol);

```

> **Return Value:** File descriptor on success, or `-1` on error.

### Parameters Breakdown

#### `domain` (Communication Domain)

Sockets exist within a specific **communication domain (Address Family)**:
Determines the method of identifying a socket (address format) and the range of communication:

| Domain | Communication | Format | Structure |
| --- | --- | --- | --- |
| **`AF_UNIX`** | On same host | File system pathname | struct sockaddr_un |
| **`AF_INET`** | IPv4 network | 32-bit IPv4 address + 16-bit port number | struct sockaddr_in |
| **`AF_INET6`** | IPv6 network | 128-bit IPv6 address + 16-bit port number | struct sockaddr_in6 |


#### `type` (Socket Type)

Specifies the communication semantics:

* **`SOCK_STREAM`** — Creates a stream-oriented socket (e.g., TCP).
* **`SOCK_DGRAM`** — Creates a datagram-oriented socket (e.g., UDP).

#### `protocol`

Specifies the particular protocol to be used with the socket. This argument is usually specified as **`0`** to automatically select the default protocol for the given domain and type.

### How do I create my Sever Socket?

```c
{...
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);

	// 1. Allow immediate reuse of the port (Essential for 42 evaluation!)
	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	
...}
```

---

## Binding a Socket: `bind()`

The `bind()` system call assigns a local network address and port number to a socket.

```c
#include <sys/socket.h>

int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);

```

> **Return Value:** `0` on success, or `-1` on error.

### Parameters Breakdown

* **`int sockfd`**\
	— The file descriptor obtained from a previous call to `socket()`.
* **`struct sockaddr* addr`**\
	— A pointer to a **sockaddr** structure specifying the address to bind to. The actual structure type passed depends on the socket domain (e.g., **struct sockaddr_in** for **AF_INET** domain).
* **`socklen_t addrlen`**\
	— Specifies the size (in bytes) of the address structure pointed to by **addr**. The **socklen_t** type is an integer type defined by SUSv3, usually 16 bytes.


### `struct sockaddr *addr`
---
> **Note:** Generic c style **struct sockaddr** and IPv4 **struct sockaddr_in** occupy exactly **16 bytes** in memory, which allows seamless casting between the two. (bind())

#### Generic Socket Address Structure (`struct sockaddr`)

```c
struct sockaddr {
    unsigned short sa_family;   // 2 bytes (Address family, e.g., AF_INET)
    char           sa_data[14]; // 14 bytes (Raw opaque address data)
};
```

#### IPv4 Specialized Structure (`struct sockaddr_in`)

```c
struct sockaddr_in {
    short          sin_family;  // 2 bytes (Domain AF_INET)
    unsigned short sin_port;    // 2 bytes (Port number in network byte order via htons())
    struct in_addr sin_addr;    // 4 bytes (IPv4 IP address struct)
    char           sin_zero[8]; // 8 bytes (Unused padding to match 16-byte total size)
};
```
### How to populate the sockaddr_in struct for my listening Socket in WEBSERV?

```c
{...
	struct sockaddr_in address;
	std::memset(&address, 0, sizeof(address));	//clean memory
	address.sin_family = AF_INET;			// for IPv4 connection
	address.sin_addr.s_addr = INADDR_ANY;	// Bind to all local interfaces (0.0.0.0)
	address.sin_port = htons(port);			// Port parsed from your .conf file

	bind(server_fd, (struct sockaddr *)& address, sizeof(address));
	//start listening
	//listen(server_fd, SOMAXCONN); 
...}
```

### Which Address do I give my server (Listening Socket)?

**Option 1**: INADDR_ANY
```c
address.sin_addr.s_addr = INADDR_ANY; 
//Listen for incoming connections on EVERY network interface available on this machine
```
**Option 2**: 127.0.0.1 = INADDR_LOOPBACK
```c
address.sin_addr.s_addr = INADDR_LOOPBACK
//ONLY accept connections originating from the exact same computer.
```

### How do i populate my **struct sockaddr_in** for my Client Socket?
```c
{
	//When Sever Socket gets a Client Request: Create Client Socket
	struct sockaddr_in client_addr;
	socklen_t addr_len = sizeof(client_addr); //make space
	int conn_fd = accept(listen_fd, (struct sockaddr*)& client_addr, &addr_len);
	/// Add the new conn_fd to your watchlist (std::vector<int> client_fds;)
}
```
**After accept()**: Your client_addr struct is no longer empty! It is now fully populated with the connected client's details.


## 🎯 Client vs. Server Addressing Behavior

| Aspect | Server Sockets | Client Sockets |
| --- | --- | --- |
| **Address Target** | Binds to a **well-known address** (fixed IP and port) known in advance by client applications. | Targets the **destination server's IP and port** when initiating a connection via `connect()`. |
| **Self-Binding** | Required via `bind()` so clients know where to reach the service. | Optional; if omitted, the OS kernel automatically assigns an ephemeral port and IP address. |
```c


## 📚 Required Header Files

```c
#include <sys/socket.h>  // Generic socket routines & struct sockaddr
#include <netinet/in.h>  // Internet protocol family structures (struct sockaddr_in, etc.)
#include <arpa/inet.h>   // Address conversion helpers (htons, inet_pton, etc.)
#include <fcntl.h>       // Non-blocking file descriptor control (fcntl)

```
---

## 🌐 Address Binding Options

* **`INADDR_ANY` (`0.0.0.0`):** Listens for incoming connections across **all** available network interfaces on the machine.
* **`INADDR_LOOPBACK` (`127.0.0.1`):** Accepts connections originating **only** from the local computer.

---

## 🛠️ Server Socket Setup Implementation

```cpp
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <iostream>
#include <unistd.h>

int create_listening_socket(int port) {
    // 1. Create a TCP socket endpoint
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) return -1;

    // 2. Allow immediate socket port reuse (Prevents "Address already in use" errors)
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 3. Populate sockaddr_in structure
    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY; // Bind to all interfaces (0.0.0.0)
    address.sin_port = htons(port);       // Convert port to network byte order

    // 4. Bind socket to the specified address & port
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        close(server_fd);
        return -1;
    }

    // 5. Start listening for incoming connections
    if (listen(server_fd, SOMAXCONN) < 0) {
        close(server_fd);
        return -1;
    }

    return server_fd;
}

```


## Listening to the Server Socket: `listening()`

```c

int listen(int sockfd, int backlog);

```
> **Return Value:** `0` on success, or `-1` on error.

### Parameters Breakdown

* **`int sockfd`**\
	— The listen() system call marks the stream socket referred to by the file descriptor sockfd as **passive**.
* **`int backlog`**\
	— The backlog argument allows us to limit the number of pending connections (Active Client Sockets that are waiting to be accepted by the listening Socket). 
    - A backlog of 100 doesn't mean a server could only handle 100 total users. It means the server could only hold 100 pending connections in the OS waiting room while the application called accept(). SUSv3 specifies that the implementation should advertise this backlog limit by defining the constant SOMAXCONN in <sys/socket.h>

**How do i listen on my Webserv Socket?**
```c
listen(sockfd, SOMAXCONN);
```

### **Exkurs: History of SOMAXCONN Constant == The Backlog Limit**
In the original BSD sockets implementation, the upper limit for backlog was only 5!\
**Before Linux 2.4.25** (until early 2000): **SOMAXCONN** was a hardcoded C macro (usually **128**) fixed inside the kernel binaries. This was possible because it HTTP/1.0 was the standard, meaning usually 1 HTML file (= 1 TCP Handshake) per connection.



---

## 🔁 The Event Loop (I/O Multiplexing with `select`)

A server runs indefinitely without burning CPU cycles. Functions like `select()` put the process into a sleeping state until kernel socket activity or a system signal wakes it up.

```cpp
#include <sys/select.h>
#include <fcntl.h>
#include <vector>
#include <iostream>
#include <cerrno>
#include <unistd.h>

void run_server_event_loop(int listen_fd) {
    std::vector<int> client_fds;

    while (get_running_flag()) {
        fd_set read_fds;
        FD_ZERO(&read_fds);

        // Watch the listening socket for incoming connection requests
        FD_SET(listen_fd, &read_fds);
        int max_fd = listen_fd;

        // Add all active connected client sockets to the watchlist
        for (size_t i = 0; i < client_fds.size(); ++i) {
            FD_SET(client_fds[i], &read_fds);
            if (client_fds[i] > max_fd) {
                max_fd = client_fds[i];
            }
        }

        // Sleep until activity occurs on ANY monitored socket descriptor
        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (activity < 0) {
            if (errno == EINTR) continue; // Woken up by system signal (e.g., Ctrl+C)
            std::cerr << "select() error!" << std::endl;
            break;
        }

        // 1. INCOMING CONNECTION REQUEST (Activity on the Listening Socket)
        if (FD_ISSET(listen_fd, &read_fds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);

            int new_fd = accept(listen_fd, (struct sockaddr*)&client_addr, &addr_len);
            if (new_fd >= 0) {
                // Set non-blocking mode on client descriptor
                fcntl(new_fd, F_SETFL, O_NONBLOCK);
                client_fds.push_back(new_fd);
                std::cout << "New client connected! FD: " << new_fd << std::endl;
            }
        }

        // 2. INCOMING DATA / DISCONNECT (Activity on existing Client Sockets)
        for (size_t i = 0; i < client_fds.size(); ++i) {
            int fd = client_fds[i];
            if (FD_ISSET(fd, &read_fds)) {
                char buffer[1024];
                int bytes_read = recv(fd, buffer, sizeof(buffer), 0);

                if (bytes_read <= 0) {
                    // Client disconnected or read error occurred
                    close(fd);
                    client_fds.erase(client_fds.begin() + i);
                    std::cout << "Client disconnected! FD: " << fd << std::endl;
                } else {
                    // Process received data buffer
                    std::cout << "Received " << bytes_read << " bytes from FD: " << fd << std::endl;
                }
            }
        }
    }
}

```

```

```
