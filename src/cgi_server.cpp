#include "../include/cgi.hpp"

//Still need to figure where to put this
//When do i Write to the child Script Process?

// AI: When epoll reports that cli->cgi.pipe_in is ready for writing (EPOLLOUT), that is when you write in chunks:

    //Writing to child
    if (req.method == "POST" && !req.body.empty()) {
        write(fd_parent[1], req.body.data(), req.body.size());    //data is send to parent_pipe and gets stored in kernel buffer until the Child(execve) reads the data from it! Child/Scripts is stuck reading until the parent closes the write end of the parent_pipe
    }
    
    //Closing write end from parent pipe. Signals EOF to child reading from the pipe (fd_parent[0]/stdin)
    //POST: Body has already been sent // GET: 0 bytes read, just continiues
    close(fd_parent[1]);

    // 4. Always read stdout the same way
    std::string cgi_output = readcgiState.output(fd_child[0]);

    close(fd_child[0]);

    int	status = 0;
    waitpid(pid, &status, 0);


    /*
    Important: Always check WIFEXITED(status) before calling WEXITSTATUS(status). 
    WEXITSTATUS is only reliable if Pocess was not terminated by an unhandeled signal.
    If the process was terminated by an unhandled signal (such as a segfault or abort), 
    WEXITSTATUS returns garbage data.
    */
    if (WIFEXITED(status)) //true (non-zero) if Child ended normally (no unhandeled signal (e.g., SIGSEGV, SIGKILL))
    { 
        int exit_code = WEXITSTATUS(status);

        if (exit_code == 127){ // execve failed, reason not important
            return http_error_response(502);
        } 
        else if (exit_code != 0){ //Script Process crashed, exit code != 0
            return http_error_response(502);
        }
    }
    else if (WIFSIGNALED(status))
    {
        // Child was killed by a signal (e.g., SIGSEGV, SIGKILL)
        int term_sig = WTERMSIG(status);
        std::cerr << "CGI process terminated by signal: " << term_sig << "\n";
    }

    CgiHandler::CgiResponse cgi_response;
    if(!CgiHandler::parseCgiOutput(cgi_output, cgi_response))
        return http_error_response(502);

    return CgiHandler::CgiToHttpResponse(cgi_response);



//// AI Eventloop:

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