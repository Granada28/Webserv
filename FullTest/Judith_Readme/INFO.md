
INFO: I moved the below inside CLient class

    void    runCgi();
    void    writeCgi();
    void    readCgi();



I base my workflow on the epoll Event Loop.
When an HTTP Request arrives, it will trigger: CLIENT BROWSER SOCKET: Reading HTTP request

            if (ready_fd == cli->_client_fd && (ev_mask & EPOLLIN))
            {
                handleClientRead(cli);
            }
The handleClientRead() will parse the HTTP Request and determine wether it is a CGI Request.
In case of CGI Request, it will validate that it follows RFC CGI Request format and runCGI() function.
The runCGI function will setup two pipes and start a child Process with execve. Two of the pipes end will be registered with Epoll!

One pipeend will be registered wth EPOLLOUT for Writing to the Child Process and one for Reading from the Child Process with EPOLLIN.
EPOLLOUT gets trigggered automatically by the kernel when the pipe buffer is empty.

            // 1. CGI STDIN PIPE: Ready to write body to CGI script
            if (ready_fd == cli->cgi.parent_out && (ev_mask & EPOLLOUT))
            {
                writeCGI(cli);  //An EPOLLOUT event on a pipe write-end is triggered simply by the availability of free space in the kernel pipe buffer, provided the read-end remains open.
            }

In case of POST request, the body gets written to the child. 
The pipe end will be closed. It needs to be deregistered from Epoll!
Now the Script will start running. And soon trigger EPOLLIN when it writes to stdout, the readEnd of the remaining pipe.

            // 2. CGI STDOUT PIPE: Ready to read output from CGI script
            else if (ready_fd == cli->cgi.parent_in && (ev_mask & (EPOLLIN | EPOLLHUP)))
            {
                readCGI(cli);
            }

When reading is finished. Pipe gets closed and deregistered from epoll.
The readCGI(cli) function will check exits Status of the Child Process. It will parse and validate the Scripts output into a CGI Response, then into a HTTP Response. 
If Any error occured, it will simply store a default error HTTP Response inside the ClientsStruct
Then, it will change the registration of the ClientSocket to EPOLLOUT.
If kernel has the ClientSocket ready, it will get triggered.
            // 4. CLIENT BROWSER SOCKET: Writing HTTP response back to browser
            else if (ready_fd == cli->_client_fd && (ev_mask & EPOLLOUT))
            {
                handleClientWrite(cli);
            }

The handleClientWrite function will send the HTTP Response that is stored inside the CLient Struct to the Browser.



void Server::runEventLoop()
{
    struct epoll_event events[MAX_EVENTS];

    while (this->_running)
    {
        // 1. Wait for I/O events (with a short timeout, e.g., 1000ms, to check CGI timeouts)
        int nfds = epoll_wait(this->_epoll_fd, events, MAX_EVENTS, 1000);
        if (nfds == -1)
        {
            if (errno == EINTR) continue; // Interrupted by signal
            break;
        }

        // 2. Iterate through triggered events
        for (int i = 0; i < nfds; ++i)
        {
            int ready_fd    = events[i].data.fd;
            uint32_t ev_mask = events[i].events;

            // A) Check if this is a listening socket -> accept new connection
            if (isListeningSocket(ready_fd))
            {
                acceptNewConnection(ready_fd);
                continue;
            }

            // B) Find the Client associated with this descriptor
            std::map<int, Client*>::iterator it = this->_client_map.find(ready_fd);
            if (it == this->_client_map.end())
                continue; // Stale or already-closed fd

            Client* cli = it->second;

            // -------------------------------------------------------------
            // C) DISPATCH BASED ON DESCRIPTOR ROLE
            // -------------------------------------------------------------

            // 1. CGI STDIN PIPE: Ready to write body to CGI script
            if (ready_fd == cli->cgi.parent_out && (ev_mask & EPOLLOUT))
            {
                writeCGI(cli);  //An EPOLLOUT event on a pipe write-end is triggered simply by the availability of free space in the kernel pipe buffer, provided the read-end remains open.
            }
            // 2. CGI STDOUT PIPE: Ready to read output from CGI script
            else if (ready_fd == cli->cgi.parent_in && (ev_mask & (EPOLLIN | EPOLLHUP)))
            {
                readCGI(cli);
            }
            // 3. CLIENT BROWSER SOCKET: Reading HTTP request
            else if (ready_fd == cli->_client_fd && (ev_mask & EPOLLIN))
            {
                handleClientRead(cli);
            }
            // 4. CLIENT BROWSER SOCKET: Writing HTTP response back to browser
            else if (ready_fd == cli->_client_fd && (ev_mask & EPOLLOUT))
            {
                handleClientWrite(cli);
            }
            // 5. Error handling
            if (ev_mask & (EPOLLERR))
            {
                handleError(cli, ready_fd);
            }
        }

        // 3. Check for hung CGI processes (504 Gateway Timeout)
        checkCgiTimeouts();
    }
}



void Server::runEventLoop()
{
    struct epoll_event events[MAX_EVENTS];

    while (this->_running)
    {
        // 1. Wait for I/O events (with a short timeout, e.g., 1000ms, to check CGI timeouts)
        int nfds = epoll_wait(this->_epoll_fd, events, MAX_EVENTS, 1000);
        if (nfds == -1)
        {
            if (errno == EINTR) continue; // Interrupted by signal
            break;
        }

        // 2. Iterate through triggered events
        for (int i = 0; i < nfds; ++i)
        {
            int ready_fd    = events[i].data.fd;
            uint32_t ev_mask = events[i].events;

            // A) Check if this is a listening socket -> accept new connection
            if (isListeningSocket(ready_fd))
            {
                acceptNewConnection(ready_fd);
                continue;
            }

            // B) Find the Client associated with this descriptor
            std::map<int, Client*>::iterator it = this->_client_map.find(ready_fd);
            if (it == this->_client_map.end())
                continue; // Stale or already-closed fd

            Client* cli = it->second;

            // -------------------------------------------------------------
            // C) DISPATCH BASED ON DESCRIPTOR ROLE
            // -------------------------------------------------------------

            // 1. CGI STDIN PIPE: Ready to write body to CGI script
            if (ready_fd == cli->cgi.pipe_in && (ev_mask & EPOLLOUT))
            {
                handleCgiWrite(cli);
            }
            // 2. CGI STDOUT PIPE: Ready to read output from CGI script
            else if (ready_fd == cli->cgi.pipe_out && (ev_mask & (EPOLLIN | EPOLLHUP)))
            {
                handleCgiRead(cli);
            }
            // 3. CLIENT BROWSER SOCKET: Reading HTTP request
            else if (ready_fd == cli->_client_fd && (ev_mask & EPOLLIN))
            {
                handleClientRead(cli);
            }
            // 4. CLIENT BROWSER SOCKET: Writing HTTP response back to browser
            else if (ready_fd == cli->_client_fd && (ev_mask & EPOLLOUT))
            {
                handleClientWrite(cli);
            }
            // 5. Error handling
            if (ev_mask & (EPOLLERR))
            {
                handleError(cli, ready_fd);
            }
        }

        // 3. Check for hung CGI processes (504 Gateway Timeout)
        checkCgiTimeouts();
    }
}