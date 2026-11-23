#include "Server.hpp"

void Server::cgiComplete(Client& cli ){

    cli.cgi.state = CGI_COMPLETE;
    cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);   // child is done, stop feeding it
    cli.cgiUnregisterFd(cli.cgi.cgi_stdout, _cgi_map);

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
            return;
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
        std::cerr << "[ERROR] waitpid() failed with error: " << strerror(errno) << std::endl;
        if (errno == ECHILD) {
            cgi.child_exited = true;
            cgi.exit_status = 0;
        } else {
            cli.cgiFail(502, _cgi_map); //Sets state to CGI_ERROR //502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
            cgi.child_exited = false;
        }
    }
    else if (r == 0)
    { 
        //std::cout << "[DEBUG] CGI child process is still running." << std::endl;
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
    static char     buffer[65536]; // Read in chunks of 64 KB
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
            return;
        }
    }
    else if (bytes_read == 0){
        std::cout << "[DEBUG] CGI EOF reached. Unregister all cgi fds" << std::endl;   
        cli.cgi.eof_reached = true;
        cli.cgiUnregisterFd(cli.cgi.cgi_stdout, _cgi_map);
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map); // This is HTTP Protocol. If stdout eof, you are allowed to close stdin

        cgi_check_child_exit(cli);
        if (cli.cgi.state == CGI_ERROR)
            return;
        if (!cli.cgi.child_exited) {
            // Output is complete (EOF), but the child has not been reaped yet.
            // Do not wait for it: answer now and reap the process later (non-blocking) in timeoutMonitor().
            cli.cgi.state = CGI_ZOMBIE;
            // Parse the _cgi.raw_output and send the 200 OK response.
            if(!cli.cgiCreateResponse()){ 
                std::cout << "[ERROR] Failed to create HTTP response from CGI output." << std::endl;
                cli.cgiFail(502, _cgi_map);  //This will Kill the Zombie Process if not dead already and overwrite CGI State with ERROR
            }
            return;
        }
        this->cgiComplete(cli);
        return;
    }
    else
    {
        std::cerr << "[ERROR] read() failed on CGI stdout." << std::endl;
        cli.cgiFail(502, _cgi_map);
        return;
    }
    // std::cout << "[DEBUG] CGI bytes read: " << bytes_read << std::endl;
}

/*
Why (cli.cgi.eof_reached = true ) but (cli.cgi.child_exited == false) does NOT always mean sth went wrong:

*** How the kernel sequentually tears down a Child Process 
    1. Closes open file descriptors first - which immediately sends EOF / EPOLLHUP to your server's epoll loop
    2. Releases memory, signals parent (SIGCHLD)
    ! This race condition with epoll getting triggered by eof  before 2. happens quite commonly
Example: A script intentionally closes stdout early to finish writing a database log before exiting.
        -> waiting ensures the transaction finishes before telling the user "Done".
*/