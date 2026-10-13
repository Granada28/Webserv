#include "Server.hpp"

static void cgiKillProcess(Client& cli){
    CgiProcess& cgi = cli.cgi;
    if (cgi.pid <= 0)
        return;                                       // no child, or already reaped

    int status = 0;
    pid_t r = waitpid(cgi.pid, &status, WNOHANG);   //dont kill blindly, if already dead,  the pid_t could have been reused meanwhile
    if (r == 0)                                       // still running
    {
        kill(cgi.pid, SIGKILL);             // sends the termination signal, but it leaves behind an entry in the process table
        waitpid(cgi.pid, &status, 0);       // returns almost instantly after SIGKILL, Unlinks the child from the kernel's process table
    }
    cgi.pid = -1;                                     // r > 0 or r < 0: nothing left to reap
}

void Client::cgiUnregisterFd(int& fd, std::map<int, int>& cgi_client_map)
{
    if (fd == -1)
        return;
    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL);
    close(fd);
    cgi_client_map.erase(fd);
    fd = -1;
}

void Client::resetCgi(CgiProcess& cgi)
{
    cgi.pid = -1;
    cgi.cgi_stdin = -1;
    cgi.cgi_stdout = -1;
    cgi.state = CGI_NOT_STARTED;
    cgi.eof_reached = false;
    cgi.child_exited = false;
    cgi.exit_status = 0;
    cgi.total_bytes_written = 0;
    cgi.total_bytes_read = 0;
    cgi.start_time = 0;
    cgi.pipe_closed = false;
    cgi.script_path.clear();
    cgi.interpreter_path.clear();
    cgi.env.clear();
    cgi.raw_output.clear();
    cgi.cgi_response = CgiResponse();
}

void Client::cgiFail(int status, std::map<int, int>& cgi_client_map)
{
   if(cgi.state != CGI_COMPLETE){
    cgiUnregisterFd(cgi.cgi_stdin, cgi_client_map);     // epoll DEL, close, erase alias, set fd to -1 (safe to call twice)
    cgiUnregisterFd(cgi.cgi_stdout, cgi_client_map);    //
    cgiKillProcess(*this);                              // kill if still running, waitpid
   }
   cgi.state = CGI_ERROR;
   this->sendErrorResponse(status);                      // queue the response, enable EPOLLOUT on the client socket
}

void Server::closeFd(int& fd)
{
    if (fd == -1)
        return;
    close(fd);
    fd = -1;
}


void Server::cgiCheckTimeout(Client& cli){
    CgiProcess& cgi = cli.cgi;

    if (cgi.state != CGI_RUNNING)
        return;

    if (time(NULL) - cli.cgi.start_time >= CGI_CLIENT_TIMEOUT_SEC)
    {
        cli.cgiFail(504, _cgi_map); //Sets state to CGI_ERROR //504 for gateway timeout. The Server did not receive a timely response from the CGI process (Gateway) = 504 Gateway Timeout
        return;
    }

    cgi_check_child_exit(cli);
    
    if(cgi.child_exited && cgi.eof_reached){
        this->cgiComplete(cli); //Sets state to CGI_COMPLETE
        return;
    }
    else if (cgi.child_exited && !cgi.eof_reached){
        std::cout << "[DEBUG] CGI child process closed its write end of the pipe but is still running." << std::endl;
        //if the parent process is stuck in EPOLLOUT trying to write the request body to cgi_stdin, The child died early without reading all input. in this case abort
        if (cgi.cgi_stdin != -1) {
            Server::closeFd(cgi.cgi_stdin);
        }
        return;
    }
    // waitpid return 0 (pid == 0)means child is still running
}