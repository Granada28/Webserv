#include "Server.hpp"

void Server::cgiComplete(Client& cli)
{
    cli.cgi.state = CGI_COMPLETE;
    cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);
    cli.cgiUnregisterFd(cli.cgi.cgi_stdout, _cgi_map);

    if (WIFEXITED(cli.cgi.exit_status))
    {
        int exit_code = WEXITSTATUS(cli.cgi.exit_status);
        if (exit_code == 0)
        {
            // std::cout << "[DEBUG] CGI exited successfully." << std::endl;
            if (!cli.cgiCreateResponse())
            {
                std::cout << "[ERROR] Failed to create HTTP response from CGI output." << std::endl;
                cli.cgiFail(502, _cgi_map);
            }
            return;
        }
        else
        {
            std::cout << "[ERROR] CGI script exited with error code: " << exit_code << std::endl;
            cli.cgiFail(502, _cgi_map);
        }
    }
    else if (WIFSIGNALED(cli.cgi.exit_status))
    {
        int sig = WTERMSIG(cli.cgi.exit_status);
        std::cout << "[ERROR] CGI crashed due to signal: " << sig << std::endl;
        cli.cgiFail(502, _cgi_map);
    }
    else
    {
        std::cout << "[ERROR] CGI Process Sys Error, waitpid() returned an "
                     "unexpected value, or the process tracking broke down entirely"
                  << std::endl;
        cli.cgiFail(500, _cgi_map);
    }
}

// In UNIX pipes, the child process exiting and the pipe reaching EOF are two
// completely separate events.
void Server::cgi_check_child_exit(Client& cli)
{
    CgiProcess& cgi = cli.cgi;
    if (cgi.child_exited || cgi.pid <= 0)
        return;

    pid_t r = waitpid(cgi.pid, &cgi.exit_status, WNOHANG);

    if (r > 0)
    {
        cgi.child_exited = true;
        cgi.pid = -1;
        // std::cout << "[DEBUG] CGI child process exited. Exit status: " <<
        // cgi.exit_status << std::endl;
    }
    else if (r < 0)
    {
        std::cerr << "[ERROR] waitpid() failed with error: " << strerror(errno) << std::endl;
        if (errno == ECHILD)
        {
            cgi.child_exited = true;
            cgi.pid = -1;
            cgi.exit_status = 0;
        }
        else
        {
            cli.cgiFail(502, _cgi_map);
            cgi.child_exited = false;
        }
    }
    else
    {
        cgi.child_exited = false;
    }
}

/*
 * Read bytes into cgi.raw_output until EOF or EAGAIN.
 * fd = cgi.cgi_stdout (read end) is registered for EPOLLIN and gets triggered
 * when the CGI child process writes its output to the write end of that pipe.
 * This function reads the output from the pipe and stores it in cgi.raw_output.
 * Because the pipe is non-blocking:
 *   If there is currently nothing to read() (but no EOF sent yet), read()
 * returns -1 and this function returns to the epoll_wait() loop until the fd
 * triggers again. Eventually, this function sets the client fd to EPOLLOUT so
 * the HTTP response can be sent even when an error occurs.
 */
void Server::readCgi(Client& cli)
{
    if (cli.cgi.cgi_stdout == -1)
        return;

    static char buffer[65536];
    ssize_t     bytes_read = read(cli.cgi.cgi_stdout, buffer, sizeof(buffer));

    if (bytes_read > 0)
    {
        cli._last_activity.tv_sec = timestamp().tv_sec;
        size_t n = static_cast<size_t>(bytes_read);

        cli.cgi.raw_output.append(buffer, n);
        cli.cgi.total_bytes_read += n;

        if (cli.cgi.total_bytes_read > MAX_CGI_OUTPUT)
        {
            std::cerr << "[ERROR] CGI output exceeded maximum allowed size of " << MAX_CGI_OUTPUT
                      << " bytes." << std::endl;
            cli.cgiFail(500, _cgi_map);
            return;
        }
    }
    else if (bytes_read == 0)
    {
        // std::cout << "[DEBUG] CGI EOF reached. Unregister all cgi fds" <<
        // std::endl;
        cli.cgi.eof_reached = true;
        cli.cgiUnregisterFd(cli.cgi.cgi_stdout, _cgi_map);
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);

        cgi_check_child_exit(cli);
        if (cli.cgi.state == CGI_ERROR)
            return;
        if (!cli.cgi.child_exited)
        {
            cli.cgi.state = CGI_ZOMBIE;
            if (!cli.cgiCreateResponse())
            {
                std::cout << "[ERROR] Failed to create HTTP response from CGI output." << std::endl;
                cli.cgiFail(502, _cgi_map);
            }
            return;
        }
        this->cgiComplete(cli);
    }
    else
    {
        std::cerr << "[ERROR] read() failed on CGI stdout." << std::endl;
        cli.cgiFail(502, _cgi_map);
    }
}
