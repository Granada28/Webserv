#include "Server.hpp"
#include "Cgi.hpp"


// setup pipes, execute child process, store cgi pipe fds inside Client struct, return.
//pipes are uni-directional => Either child OR parent writes to it.
//Get: Only Child writes Script result to parent. Parent does not write to child. (Parent passed Query to Child via argv[), not via pipe]
//POST: Both need to write to each other (Parent writes Body to Child, Child writes result back to Parent)
//I always setup both pipes, because its not much complexity to close unnecesary pipes.
bool CgiHandler::execCgi(CgiProcess& cgi)
{
    
    int parent_to_child[2]; // Parent writes -- child reads HTTP Body // only needed for POST but always setup for simplicity
    if (pipe(parent_to_child) < 0) {
        std::cerr << "[ERROR] Failed to create pipe for CGI stdin." << std::endl;
        return false;
    }

    int child_to_parent[2];  // Child writes -- parent reads CGI Response result //always needed
    if (pipe(child_to_parent) < 0) {
        close(parent_to_child[0]); // Closes read end of first pipe
        close(parent_to_child[1]); // Closes write end of first pipe
        std::cerr << "[ERROR] Failed to create pipe for CGI stdout." << std::endl;
        return false;
    }
    //Always set nonblocking
    if(!set_nonblocking(parent_to_child[1]) || !set_nonblocking(child_to_parent[0])){
        std::cerr << "[ERROR] Failed to set CGI pipes to non-blocking mode." << std::endl;
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        std::cerr << "[ERROR] Failed to fork CGI process." << std::endl;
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

        //std::cerr << "[DEBUG CHILD] CGI Environment Variables built successfully." << std::endl;
        char** env  = CgiHandler::envMapToChar(cgi.env); //execve expects c style
        char** argv = CgiHandler::buildArgv(cgi); // e.g. "/usr/bin/python3" or ""

        const char* binaryToExec    = cgi.interpreter_path.empty() 
                                    ? cgi.script_path.c_str() 
                                    : cgi.interpreter_path.c_str();

        execve(binaryToExec, argv, env);
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    //Parent Process
    close(child_to_parent[1]); 
    close(parent_to_child[0]); //close fds the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)    
    
    // Safe pipe fds for epollsetup before returning
    cgi.cgi_stdout = child_to_parent[0];   //parent always reads from child
    cgi.cgi_stdin = parent_to_child[1];   // Safe fds for epollsetup before returning

    cgi.pid = pid;
    
    return true; //all good in parent process
}


void Server::serve_Cgi(Client& cli)
{ 
    cli.buildEnvMap();
    
    if(!CgiHandler::execCgi(cli.cgi)){
        std::cout << "[ERROR] Failed setup and execute CGI script: " << cli.cgi.script_path << std::endl;
        cli.sendErrorResponse(500); 
        return;
    }

    cli.cgi.state = CGI_RUNNING;
    cli.cgi.start_time = time(NULL);
    
    if(!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdout, EPOLLIN)){    //Setup epoll for READING output
        std::cout << "[ERROR] Failed to add CGI stdout to epoll for reading: " << cli.cgi.script_path << std::endl;
        cli.cgiFail(500, _cgi_map);
        return;
    }
    std::cout << "[DEBUG] Added CGI stdout to epoll" << std::endl;
    
    if(cli.parser.request.method == "GET"){
        std::cout << "[DEBUG] GET request, closing CGI stdin pipe" << std::endl;
        Server::closeFd(cli.cgi.cgi_stdin); // Parent does not write to child
    }
    else if (cli.parser.request.method == "POST"){
        const std::string& body = cli.parser.request.body;
        if (body.empty())
        {
            std::cout << "[DEBUG] POST request with empty body, closing CGI stdin pipe" << std::endl;
            Server::closeFd(cli.cgi.cgi_stdin);          // close now: script sees EOF
            return;
        }
        cli.cgi.total_bytes_written = 0;
        if(!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdin, EPOLLOUT)){    //Setup epoll for READING output
            std::cout << "[ERROR] Failed to add CGI stdin to epoll for writing: " << cli.cgi.script_path << std::endl;
            cli.cgiFail(500, _cgi_map);
            return;
        }
        
        std::cout << "[DEBUG] Added CGI stdin to epoll" << std::endl;
    }
    sleep(1); // Give the child process a moment to start and potentially write output before the parent continues. This is a simple way to avoid race conditions in this example. In production, consider using proper synchronization mechanisms.
    std::cout << "[DEBUG] CGI process started with PID: " << cli.cgi.pid << std::endl;
    //exit(0);
    return;        
}


