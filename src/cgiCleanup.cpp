#include "Server.hpp"

static void killChildProcess(Client& cli){
    CgiProcess& cgi = cli.getCgiProcess();
    if (cgi.pid <= 0)
        return;                                       // no child, or already reaped

    int status = 0;
    pid_t r = waitpid(cgi.pid, &status, WNOHANG);
    if (r == 0)                                       // still running
    {
        kill(cgi.pid, SIGKILL);
        waitpid(cgi.pid, &status, 0);                 // returns almost instantly after SIGKILL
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

void Server::unregisterCgiFd(int& fd)
{
    if (fd == -1)
        return;
    epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
    close(fd);
    this->cgi_to_client.erase(fd);
    fd = -1;
}


void Server::failCgi(Client& cli, int status)
{
    unregisterCgiFd(cli.getCgiProcess().cgi_stdin);     // epoll DEL, close, erase alias, set fd to -1 (safe to call twice)
    unregisterCgiFd(cli.getCgiProcess().cgi_stdout);    //
    killChildProcess(cli);                              // kill if still running, waitpid
    cli.sendErrorResponse(status);                      // queue the response, enable EPOLLOUT on the client socket
}

void finishCgi(Client& cli){
    unregisterCgiFd(cli);

}

void Server::checkCgiTimeout(Client& cli){
    CgiProcess& cgi = cli.getCgiProcess();

    if (cgi.state == CGI_RUNNING)
    {
        int status = 0;
        pid_t r = waitpid(cgi.pid, &status, WNOHANG);
        if (r > 0){
            readCgi_child_finished(*this, cli, status);
        }
        else if (r < 0){ 
            failCgi(cli, 502);
        }
        else if (now - cli.cgiStartTime() > CGI_TIMEOUT_SEC)
        {
            failCgi(cli, 504);
        }
    }
}