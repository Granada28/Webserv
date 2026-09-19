## In a Webserv Context, I cannot wait for a child process status exit code can i?

**You do not wait for the Child process with waitpid.**\
The pipes get registered with epoll. 
Server wakes up every 1 second and checks epoll events.
**When Child finishes, it sends EOF to pipe, which will trigger and EpollEvent**\
>The Server will know the Child finished because read() on child_to_parent[0] will return 0 (EOF) (or trigger an EPOLLHUP).\
This is because in Linux, when a child process exits, the kernel automatically closes all its open file descriptors (including STDOUT_FILENO / child_to_parent[1]).\
**All pipes get unregistered from epoll and the Cgi Process will erased from active CGIProcess list**

### What if the Python script has an infinite loop and never closes the pipe?

No, you give the entire CGI Process (writing to child, running script and reading from script) a defined **CGI_TIMEOUT** (normally 5 seconds).\
You register active Scripts in a List, that gets checked every 1 second, if one Clients CGI Process exeeded that CGI_Timeout

> You need yo register all active CGI scripts in a list and check for timeout
> In your Client or CgiState struct, store a timestamp when you fork:\
    client.cgiState.start_time = std::time(NULL); // or clock_gettime

# EPOLL Wait


**epoll_wait(..., 1000) is just an alarm clock.** It does not check anything itself. It simply ensures your server wakes up at least once a second (instead of sleeping forever when there's no traffic) so your C++ code gets a chance to run.\
<b>

## Don't Check Every FD Individually!
<b>

A single client connection might involve up to 3 file descriptors:
1. The client socket (HTTP traffic)
2. Client Pipe 1: parent_to_child[1] (Writing POST body)
3. Client Pipe 2: child_to_parent[0] (Reading CGI response) -> This will Catch a Hanging CGI Process!


When epoll_wait wakes up, you only need to check two logical categories of timeouts:
1. Active CGI scripts (cgiState.start_time)\
    -> Kill script, return 504 Gateway Timeout.
2. The Client Socket (client.last_activity)\
    -> Close socket, return 408 Request Timeout or cleanly drop idle connection.

```
CPP

    for (each client) {

    // --- 1. CGI Timeout Check (Priority) ---
    if (client.cgiState.is_active) {
        if (now - client.cgiState.start_time > CGI_TIMEOUT) { // e.g. 5 seconds
            // Script hung (e.g., while True: pass)
            kill(client.cgiState.pid, SIGKILL);
            waitpid(client.cgiState.pid, NULL, WNOHANG);

            // Clean up both pipe ends if open
            closeAndRemoveFromEpoll(client.cgiState.parent_in);
            closeAndRemoveFromEpoll(client.cgiState.parent_out);
            client.cgiState.is_active = false;

            // Prepare 504 Gateway Timeout and queue it for client socket
            client.sendErrorResponse(504);
        }
        // Skip checking regular client socket timeout while CGI is busy
        continue; 
    }

    // --- 2. Client HTTP Socket Timeout Check ---
    // (Handles slowloris attacks, dropped Wi-Fi, idle keep-alive connections)
    if (now - client.last_activity > CLIENT_TIMEOUT) { // e.g. 30 to 60 seconds
        // Client went silent or abandoned connection
        closeAndRemoveFromEpoll(client.socket_fd);
        destroyClient(client);
    }
}
```

## Registering a fd with epoll means telling the kernel about it right?
## What variables does my server need to store the fds of client socket and the fds of active cgi processes, o that i can easily check for them i an epoll event was triggered. 



Yes, exactly: registering an FD with epoll via epoll_ctl(..., EPOLL_CTL_ADD, ...) is telling the Linux kernel to monitor that descriptor in kernel space and alert you via epoll_wait() whenever it is ready for reading or writing.

However, epoll_wait() only gives you back the triggered FD and the event flags (EPOLLIN, EPOLLOUT, EPOLLHUP). The kernel does not tell you what that FD belongs to. Your C++ server must maintain user-space lookup tables to know:

Is this a server listener, a client connection, a CGI pipe to read, or a CGI pipe to write?

Which Client object owns this FD?