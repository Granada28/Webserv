#include "Server.hpp"

static voidcgiKillProcess(Client& cli){
    CgiProcess& cgi = cli.getCgiProcess();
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

void closeFd(int& fd)
{
    if (fd == -1)
        return;
    close(fd);
    fd = -1;
}

void Server::cgiUnregisterFd(int& fd)
{
    if (fd == -1)
        return;
    epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
    close(fd);
    this->cgi_to_client.erase(fd);
    fd = -1;
}


void Server::cgiFail(Client& cli, int status)
{
   CgiProcess& cgi = cli.getCgiProcess();
   if(cgi.state != CGI_COMPLETE){
    cgiUnregisterFd(cgi.cgi_stdin);     // epoll DEL, close, erase alias, set fd to -1 (safe to call twice)
    cgiUnregisterFd(cgi.cgi_stdout);    //
    cgiKillProcess(cli);                              // kill if still running, waitpid
   }
   cli.getCgiProcess().state = CGI_ERROR;
   cli.sendErrorResponse(status);                      // queue the response, enable EPOLLOUT on the client socket
}

voidf Server::finishCgi(Client& cli){
   cgiUnregisterFd(cli);
   cgiSendResponse(cli);
}

void Server::cgiCheckTimeout(Client& cli){
    CgiProcess& cgi = cli.getCgiProcess();

    if (cgi.state != CGI_RUNNING)
        return;

    if (now - cli.cgiStartTime() > CGI_TIMEOUT_SEC)
    {
        cgiFail(cli, 504);
        return;
    }

    cgi_check_child_exit(cli);
    
    if(cgi.child_exited && cgi.eof_reached){
        this->cgiFinalize(cli); //Sets state to CGI_COMPLETE
        return;
    }
    else if (cgi.child_exited && !cgi.eof_reached){
        this->cgiFail(cli);
    }
    // waitpid return 0 (pid == 0)means child is still running
}