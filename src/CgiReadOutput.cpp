#include "Server.hpp"


static void readCgi_child_finished(Server& srv, Client& cli, int exit_status) {
    (void)srv; // Unused parameter
    if(WIFEXITED(exit_status))
    { 
        // child finished normally (exit() or return from main())
        int exit_code = WEXITSTATUS(exit_status);
        
        if (exit_code == 0)
        {   
            // Child returned 0
            // Success! The script finished normally and returned 0.
            std::cout << "[DEBUG] CGI exited successfully." << std::endl;
            cli.create_cgi_response(); //result > 0 and exit_code == 0: Success! Parse the _cgi.raw_output and send the 200 OK response.
            return;
        } 
        else
        {   
            // Child returned an error code
            cli.getCgiProcess().state = CGI_ERROR;
            cli.statusCode() = 500;
            std::cout << "[ERROR] CGI script exited with error code: " << exit_code << std::endl;
            cli.sendErrorResponse(500); //result > 0 and exit_code != 0: Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
            return;
        }
    } 
    else if (WIFSIGNALED(exit_status)) 
    { 
        // child finished due to signal
        cli.getCgiProcess().state = CGI_ERROR;
        cli.statusCode() = 500; 
        int sig = WTERMSIG(exit_status);
        std::cout << "[ERROR] CGI crashed due to signal: " << sig << std::endl;
        cli.sendErrorResponse(500);  //WIFSIGNALED: Script crashed from a signal. Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
    }
    else
    {
        // result <= 0. waitpid() failed, returned an unexpected value, or the process tracking broke down entirely
        // technically, you could also check for WIFSTOPPED and WIFCONTINUED, but those are less common in this context. If this happens, just handle it as an error (last else case) and send a 500 Internal Server Error to the client.
        cli.getCgiProcess() .state = CGI_ERROR;
        cli.statusCode() = 502;
        std::cout << "[ERROR] CGI failed or waitpid error." << std::endl;
        cli.sendErrorResponse(502); // 502 for gateway/process communication failures (waitpid errors). The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
    }
}



static void readCgi_eof_reached(Server& srv, Client& cli) {
    // std::cout << "[DEBUG] read() returned 0 bytes (EOF)" << std::endl;
    // Unregister the pipe from epoll (epoll_ctl(..., EPOLL_CTL_DEL, ...)).
    std::cout << "[DEBUG] CGI child process finished." << std::endl;
    
    srv.unregisterFd(cgi.cgi_stdout); 

    int status = 0;
    pid_t r;
    r = waitpid(cli.getCgiProcess().pid, &status, WNOHANG);   //does not wait, it checks the childs status and returns immediately.
    
    if(r > 0){
        cli.getCgiProcess().state = CGI_COMPLETE;
        finishCgi(cli);
        readCgi_child_finished(srv, cli, status);
        return;
    }
    else if (r < 0){
        cli.getCgiProcess().state = CGI_ERROR;
        std::cerr << "[ERROR] waitpid() failed with error: " << strerror(errno) << std::endl;
        cli.statusCode() = 502;
        cli.sendErrorResponse(502); // // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
    }
    else if (r== 0)
    { //NEED TO RETHINK THIS. If the child is still running, we should not send a response yet. Need to tell the server to keep monitoring the child process until it finishes. Maybe set a flag in the Client struct to indicate that the CGI process is still running, and check that flag in the main event loop.
        cli.getCgiProcess().state = CGI_RUNNING;
        std::cout << "[DEBUG] CGI child process closed its write end of the pipe but is still running." << std::endl;
        sleep(1);
        r = waitpid(cli.getCgiProcess().pid, &status, WNOHANG);
        if(r > 0){
            cli.getCgiProcess().state = CGI_COMPLETE;
            std::cout << "[DEBUG] CGI child process finished." << std::endl;
            readCgi_child_finished(srv, cli, status);
        }
    }
}

/*
 * read bytes into _cgi.raw_output until EOF or EAGAIN.
 * fd = _cgi.cgi_stdout (read end) is registered for EPOLLIN and gets triggered when the CGI child process writes its output to the write end of that pipe.
 * This function reads the output from the pipe and stores it in _cgi.raw_output, then parses it into _cgi.cgi_response. 
 * Because the pipe is non-blocking: 
    * If there is currently nothing to read() (but no EOF or error was sent), read() returns -1 and sets errno to EAGAIN or EWOULDBLOCK.
    * This function returns to epollwait() loop, and program only returns here when the fd gets triggered again.
 * When the CGI response is fully read and parsed, it gets stored as a HTTP response inside the CLient Struct,
   -> Then the Client FD gets registered for EPOLLOUT. ALL WITHIN THIS FUNCTION!
 * Eventually, this function will ALWAYS set the Client FD to EPOLLOUT so that the HTTP response can be sent to the client, even when error occurs.
 * Waitpid inside this function is for testing only\
 * Info: Default capacity of a linux pipe (=kernel buffer) is 65,536 bytes. read() takes up to the exact size of the destination buffer you pass to it.
 *  -> So looping read() ist the best solution. The bytes inside the kerne buffer are read in chunks
*/
//collect data, and notice EOF.
void Server::readCgi(Client& cli)
{
    // std::cout << "[DEBUG] readCgi() called for client fd: " << _client_fd << std::endl;

    CgiProcess& cgi = cli.getCgiProcess();
    if (cgi .cgi_stdout == -1){
        return;
    }
    char    buffer[4096]; // Read in chunks of 4 KB
    ssize_t  bytes_read;

    //!X while(true) : Subject rule: every read/write must be preceded by an epoll readiness check. A loop makes extra reads that epoll never approved.
    bytes_read = read(cgi.cgi_stdout, buffer, sizeof(buffer));

    if (bytes_read > 0){
        size_t n = static_cast<size_t>(bytes_read);

        cgi .raw_output.append(buffer, n);           // Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
        cgi .total_bytes_read += n;

        if (cgi .total_bytes_read > MAX_CGI_OUTPUT)  // CGI OUTPUT IS TOO LARGE
            failCgi(cli, 500);
        }
        return;
    }
    if (bytes_read == 0)                                       // EOF reached, child closed write end of pipe
        readCgi_eof_reached(*this, cli);
    // else if( bytes_read < 0){           // read returns -1 if there are more bytes to read
    //     return; // See comment below
    // }
}

/*
What if read returns -1 is in case of a real error?

Subject forbids to check errno after read or write operation!
// if( bytes_read < 0){
// if (errno == EAGAIN || errno == EWOULDBLOCK){        // No more data to read at the moment, return and wait for the next epoll event
//     return;
// else 
//  failCgi(cli, 500); //!! REAL ERROR

A read returning -1 on a pipe that epoll just reported readable is very rare. 
The realistic causes are EINTR (only if you install signal handlers) or a spurious wakeup.
Both are transient, so ignoring them is correct.

One could check via:
else if (n < 0)
{
    if (++cgi.read_failures >= 3)   // reset to 0 on every successful read
        failCgi(cli, 502);
    // otherwise: return and wait for the next epoll event
}

*/

