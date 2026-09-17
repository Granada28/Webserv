#include "../include/Server.hpp"
#include "../../include/cgi.hpp"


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
                handleCgiWrite(cli);
            }
            // 2. CGI STDOUT PIPE: Ready to read output from CGI script
            else if (ready_fd == cli->cgi.parent_in && (ev_mask & (EPOLLIN | EPOLLHUP)))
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