#include "../../include/cgi.hpp"

//Still need to figure where to put this
//When do i Write to the child Script Process?

// AI: When epoll reports that cli->cgi.parent_out is ready for writing (EPOLLOUT), that is when you write in chunks:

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


