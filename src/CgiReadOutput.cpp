#include "Server.hpp"

void Server::cgiComplete(Client& cli ){

    cli.cgi.state = CGI_COMPLETE;

    if(WIFEXITED(cli.cgi.exit_status))
    { 
        int exit_code = WEXITSTATUS(cli.cgi.exit_status);
        
        if (exit_code == 0){   
            // Success! The script finished normally and returned 0.
            // All cgi fds are unregistered from epoll and clientcgi map at this point
            std::cout << "[DEBUG] CGI exited successfully." << std::endl;
            if(!cli.cgiCreateResponse()){ //result > 0 and exit_code == 0: Success! Parse the _cgi.raw_output and send the 200 OK response.
                std::cout << "[ERROR] Failed to create HTTP response from CGI output." << std::endl;
                cli.cgiFail(502, _cgi_map);
            }
        } 
        else{   
            std::cout << "[ERROR] CGI script exited with error code: " << exit_code << std::endl;
            cli.cgiFail(502, _cgi_map); //result > 0 and exit_code != 0: Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
        }
    } 
    else if (WIFSIGNALED(cli.cgi.exit_status)) 
    { 
        int sig = WTERMSIG(cli.cgi.exit_status);
        std::cout << "[ERROR] CGI crashed due to signal: " << sig << std::endl;
        cli.cgiFail(502, _cgi_map);  //WIFSIGNALED: Script crashed from a signal. Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
    }
    else
    {
        std::cout << "[ERROR] CGI Process Sys Error, waitpid() returned an unexpected value, or the process tracking broke down entirely" << std::endl;
        // technically, you could also check for WIFSTOPPED and WIFCONTINUED, but those are less common in this context. If this happens, just handle it as an error (last else case) and send a 500 Internal Server Error to the client.
        cli.cgiFail(500, _cgi_map);
    }
}

//  * In UNIX pipes, the child process exiting and the pipe reaching EOF are two completely separate events.
void Server::cgi_check_child_exit(Client& cli) {
    
    CgiProcess& cgi = cli.cgi;

    pid_t r;
    r = waitpid(cgi.pid, &cgi.exit_status, WNOHANG);   //does not wait, it checks the childs status and returns immediately.
    
    if(r > 0){
        cgi.child_exited = true; 
        std::cout << "[DEBUG] CGI child process exited. Exit status: " << cgi.exit_status << std::endl;
    }
    else if (r < 0){
        std::cerr << "[ERROR] waitpid() failed with error. " << std::endl;
        cli.cgiFail(502, _cgi_map); //Sets state to CGI_ERROR //502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
        std::cerr << "[ERROR] waitpid() failed with error: " << std::strerror(errno) << std::endl;
        cgi.child_exited = false;
    }
    else if (r == 0)
    { 
        std::cout << "[DEBUG] CGI child process closed its write end of the pipe but is still running." << std::endl;
        cgi.child_exited = false;
    }
}

/*
 * read bytes into _cgi.raw_output until EOF or EAGAIN.
 * fd = _cgi.cgi_stdout (read end) is registered for EPOLLIN and gets triggered when the CGI child process writes its output to the write end of that pipe.
 * This function reads the output from the pipe and stores it in _cgi.raw_output.
 * Because the pipe is non-blocking: 
    * If there is currently nothing to read() (but no EOF sent yet), read() returns -1, and this function returns to epollwait() loop, and program only returns here when the fd gets triggered again.
 * Eventually, this function will ALWAYS set the Client FD to EPOLLOUT so that the HTTP response can be sent to the client, even when error occurs.
*/
//collect data, and notice EOF.
void Server::readCgi(Client& cli)
{
    if (cli.cgi.cgi_stdout == -1)
        return;
    char     buffer[4096]; // Read in chunks of 4 KB
    ssize_t  bytes_read;

    //!X while(true) : Subject rule: every read/write must be preceded by an epoll readiness check. A loop makes extra reads that epoll never approved.
    bytes_read = read(cli.cgi.cgi_stdout, buffer, sizeof(buffer));

    if (bytes_read > 0){                            // read() sucessfull
		
		cli._last_activity.tv_sec = timestamp().tv_sec;
        size_t n = static_cast<size_t>(bytes_read);

        cli.cgi.raw_output.append(buffer, n);          // Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
        cli.cgi.total_bytes_read += n;

        if (cli.cgi.total_bytes_read > MAX_CGI_OUTPUT){ // CGI OUTPUT IS TOO LARGE
            std::cerr << "[ERROR] CGI output exceeded maximum allowed size of " << MAX_CGI_OUTPUT << " bytes." << std::endl;
            cli.cgiFail(500, _cgi_map);
        }

    }
    else if (bytes_read == 0){
        std::cout << "[DEBUG] CGI EOF reached. Unregister cgi.stdout" << std::endl;   
        cli.cgi.eof_reached = true;
        cli.cgiUnregisterFd(cli.cgi.cgi_stdout, _cgi_map);

        cgi_check_child_exit(cli);
        if (cli.cgi.child_exited) {
            this->cgiComplete(cli);
            return;
        }
    }
    std::cout << "[DEBUG] CGI total bytes read: " << cli.cgi.total_bytes_read << std::endl;
}   
/*
What if read returns -1 is in case of a real error?

Subject forbids to check errno after read or write operation!
// if( bytes_read < 0){
// if (errno == EAGAIN || errno == EWOULDBLOCK){        // No more data to read at the moment, return and wait for the next epoll event
//     return;
// else 
//  cgiFail(cli, 500); //!! REAL ERROR

A read returning -1 on a pipe that epoll just reported readable is very rare. 
The realistic causes are EINTR (only if you install signal handlers) or a spurious wakeup.
Both are transient, so ignoring them is correct.

One could check via:
else if (n < 0)
{
    if (++cgi.read_failures >= 3)   // reset to 0 on every successful read
        cgiFail(cli, 502);
    // otherwise: return and wait for the next epoll event
}

*/

/*


read() == 0 tells you: "There is no more data left in the pipe."
waitpid() > 0 tells you: "The process has exited and its exit code is ready."


You need both conditions to be satisfied before you can safely build and send the CGI response to the client.

A fast CGI script can write 20 KB of data and call exit(0) -> Child exits first, data still in pipe:
If your timeout loop checks waitpid() and triggers readCgi_child_finished, you will stop reading before you have emptied the OS pipe buffer! The client receives an incomplete or empty response.
*/