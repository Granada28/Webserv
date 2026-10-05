#include "Server.hpp"


// setup pipes, execute child process, store cgi pipe fds inside Client struct, return.
//pipes are uni-directional => Either child OR parent writes to it.
//Get: Only Child writes Script result to parent. Parent does not write to child. (Parent passed Query to Child via argv[), not via pipe]
//POST: Both need to write to each other (Parent writes Body to Child, Child writes result back to Parent)
//I always setup both pipes, because its not much complexity to close unnecesary pipes.
bool CgiHandler::execCgi(CgiProcess& _cgi, Client& cli)
{
    
    int parent_to_child[2]; // Parent writes -- child reads HTTP Body // only needed for POST but always setup for simplicity
    if (pipe(parent_to_child) < 0) {
        return false;
    }

    int child_to_parent[2];  // Child writes -- parent reads CGI Response result //always needed
    if (pipe(child_to_parent) < 0) {
        close(parent_to_child[0]); // Closes read end of first pipe
        close(parent_to_child[1]); // Closes write end of first pipe
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        return false;
    }
    //std::cout << "[DEBUG CHILD] Forked CGI child process with PID: " << _cgi.pid << std::endl;
    if(pid == 0){//this is the child process. Parent has pid > 0

        
        dup2(child_to_parent[1], STDOUT_FILENO);    //child must always write to pipe
        dup2(parent_to_child[0], STDIN_FILENO);     //direct child stdin to read from parent, in case of GET, stdin will be "ignored": parent closes write end immediatly, does not affect child

        //close all fds the Child will not use anymore
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);

        //std::cerr << "[DEBUG CHILD] builing envMap executing CGI script..." << std::endl;

        std::map<std::string, std::string> envMap = CgiHandler::buildEnv(cli);  //convert HTTP Request data to env for child use map first. convert to char** for execve() later
        //std::cerr << "[DEBUG CHILD] CGI Environment Variables built successfully." << std::endl;
        char** env  = CgiHandler::envMapToChar(envMap); //execve expects c style
        char** argv = CgiHandler::buildArgv(cli.getCgiProcess()); // e.g. "/usr/bin/python3" or ""

        const char* binaryToExec = _cgi.interpreter_path.empty() ? _cgi.script_path.c_str() : _cgi.interpreter_path.c_str();

        execve(binaryToExec, argv, env);
        perror("execve");
        (void)argv;
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    //Parent Process
    close(child_to_parent[1]); 
    close(parent_to_child[0]); //close fds the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)    
    
    // Safe pipe fds for epollsetup before returning
    _cgi.cgi_stdout = child_to_parent[0];        //parent always reads from child
    _cgi.cgi_stdin = parent_to_child[1];   // Safe fds for epollsetup before returning

    _cgi.pid = pid;
    
    return true; //all good in parent process
}





/*
    * fork process, setup pipes
    * set pipes to non-blocking
    * register cgi_stdout for EPOLLIN (always need to read childs output
    * For POST, immediately attempt one nonblocking write to cgi_stdin.
    * If everything was written or GET, close cgi_stdin immediately.
    * If write() returns EAGAIN / only partially writes, then register cgi_stdin for EPOLLOUT
    * Return to the event loop.

*/
void Server::runCgi(Client& cli)
{ 
    //Setup pipes, fork(), and execve()
    if(!CgiHandler::execCgi(_cgi, *this)){
        sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be started, cleanup was handeled inside, no need to close Client connection
        return;
    }

    CgiProcess& cgi = cli.getCgiProcess();

    cgi.state = CGI_RUNNING;
    cgi.start_time = time(NULL);
    
    //Always set nonblocking
    if(!set_nonblocking(cgi.cgi_stdin || set_nonblocking(cgi.cgi_stdout){
        cgiFail(cli);
        return;
    }
    
    if(!addPipe_to_epoll(this->epoll_fd, cgi.cgi_stdout, EPOLLIN)){    //Setup epoll for READING output
        cgiFail(cli);
        return;
    }
    std::cout << "[DEBUG] Added CGI stdout to epoll" << std::endl;
    
    if(parser.request.method == "GET"){
        Server::closeFd(cgi.cgi_stdin); // Parent does not write to child
    }
    else if (parser.request.method == "POST"){
        const std::string& body = cli.parser.request.body;
        if (body.empty())
        {
            Server::closeFd(cgi.cgi_stdin);          // close now: script sees EOF
            return;
        }
        cgi.bytes_left = body.size();
        cgi.total_bytes_written = 0;
        if(!addPipe_to_epoll(cli, cgi.cgi_stdin, EPOLLOUT)){    //Setup epoll for READING output
            cgiFail(cli);
            return;
        }
        std::cout << "[DEBUG] Added CGI stdin to epoll" << std::endl;
    }

    std::cout << "[DEBUG] Finished writing to CGI child process (fd: " << cgi.cgi_stdin << ")." << std::endl;

    return;        
}