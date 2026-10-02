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

    int pid = fork();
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
    _cgi.start_time = time(NULL);
    _cgi.is_active = true;
    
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
void Client::runCgi(std::map<int, Client>& _client_map)
{ 
    //Setup pipes, fork(), and execve()
    if(!CgiHandler::execCgi(_cgi, *this)){
        sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be started
        //cleanupcgi
        return;
    }
    //This is the parent process basically directly after fork()
    _cgi.state = CGI_RUNNING;
    //add client to server.active_cgi_clients list for timeout tracking (if needed)

    // 🚧   activate later in real program 🚧 
    
    //Always set nonblocking
    set_nonblocking(_cgi.cgi_stdin);
    set_nonblocking(_cgi.cgi_stdout);

    std::cout << "[DBEUG] Set pipes non bloking" << std::endl;

    _client_map.insert(std::make_pair(_cgi.cgi_stdout, *this)); //register the Client pointer in the global map for epoll event handling
    //_client_map[_cgi.cgi_stdout] = this;

    //Setup epoll for READING output
    add_to_epoll(this->epoll_fd, _cgi.cgi_stdout, EPOLLIN);
    //server.active_cgi_clients.push_back(&cli); // Maybe For Fast (timeout) tracking with direct pointer access: std::list<Client*> active_cgi_clients;
    
    std::cout << "[DEBUG] Added CGI stdout to epoll" << std::endl;
    if(parser.request.method == "GET"){
        //Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdin); //remove from epoll if it was registered
        closeCgiWritePipe(); //close the write end if GET request
        close(_cgi.cgi_stdin); // Parent does not write to child
        _cgi.cgi_stdin = -1;
    }
    else if (parser.request.method == "POST"){  
        // std::cout << "[DEBUG] First attempt to write HTTP Request body to CGI child process (fd: " << std::endl;
        _cgi.body_to_write = parser.request.body.data();
        _cgi.bytes_left = parser.request.body.size();
        _cgi.total_bytes_written = 0;
        Client::writeCgi(_client_map);             //first attempt to write the body to the child process. If the pipe is full, this function will return and wait for the next epoll event to write more.
        if (_cgi.bytes_left > 0 && _cgi.state == CGI_RUNNING) {
            std::cout << "[DEBUG] HttpRequest body not fully written to Child. Need to register fd for epollout!"<< std::endl;
            //epoll_add(_cgi.parent_out, EPOLLOUT);
        }
        else if (_cgi.state == CGI_ERROR) {
            std::cerr << "[ERROR] Failed to write HTTP Request body to CGI child process." << std::endl;
            sendErrorResponse(500); //send 500 Internal Server Error to client because the CGI process could not be written to
            return;
        }
    }

    std::cout << "[DEBUG] Finished writing to CGI child process (fd: " << _cgi.cgi_stdin << ")." << std::endl;

    return;        
}