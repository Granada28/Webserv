#include "Server.hpp"
#include "Cgi.hpp"

/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function gets called from the epoll event loop when the parent pipe is ready for writing (EPOLLOUT).
 * This function closes fd if bodyis fully written.
*/
void Server::writeCgi(Client& cli) {

	const std::string& body = cli.parser.request.body;
	
    if (cli.cgi.cgi_stdin == -1)
	return;
	
    size_t left = body.size() - cli.cgi.total_bytes_written;
    size_t chunk = (left < 1048576) ? left : 1048576;       // cap per event to not overload write call
	
    ssize_t n = write(
		cli.cgi.cgi_stdin,
		body.c_str() + cli.cgi.total_bytes_written,
		chunk
	);
    if (n > 0){
		cli._last_activity.tv_sec = timestamp().tv_sec;
		cli.cgi.total_bytes_written += static_cast<size_t>(n);  
	}
    else{
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);    // EOF/error on pipe -> stop writing
        return;
    }

    if (cli.cgi.total_bytes_written >= body.size())
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);                    // closing gives the script EOF
}


// setup pipes, execute child process, store cgi pipe fds inside Client struct, return.
// pipes are uni-directional => Either child OR parent writes to it.
bool CgiHandler::execCgi(CgiProcess& cgi)
{
    // open pipe that Server=/Parent write sto (only needed for POST but always setup for simplicity
    int parent_to_child[2];
    if (pipe(parent_to_child) < 0) {
        std::cerr << "[ERROR] Failed to create pipe for CGI stdin." << std::endl;
        return false;
    }

    // open pipe that child can write its outpput to (needed for any kind of cgi request)
    int child_to_parent[2];
    if (pipe(child_to_parent) < 0) {
        std::cerr << "[ERROR] Failed to create pipe for CGI stdout." << std::endl;
        close(parent_to_child[0]);
        close(parent_to_child[1]);
        return false;
    }

    //Always set cgi fds nonblocking
    if(!set_nonblocking(parent_to_child[1]) || !set_nonblocking(child_to_parent[0])){
        std::cerr << "[ERROR] Failed to set CGI pipes to non-blocking mode." << std::endl;
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "[ERROR] Failed to fork CGI process." << std::endl;
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        return false;
    }
    //std::cout << "[DEBUG CHILD] Forked CGI child process with PID: " << _cgi.pid << std::endl;
    if(pid == 0){//this is the child process. Parent has pid > 0

        // dup2(fd1, fd2) makes fd2 point to the same file description as fd1 == Creating an additional reference
        dup2(child_to_parent[1], STDOUT_FILENO);    // make STDOUT point to write end of childs pipe.
        dup2(parent_to_child[0], STDIN_FILENO);     // make STDIN point to read end of parents pipe.

        //close evrything Child will not use anymore
        close(child_to_parent[1]); close(parent_to_child[0]); // Close redundant references. Leaves STDOUT_FILENO and STDIN_FILENO as the only references in this child process
        close(child_to_parent[0]); close(parent_to_child[1]); // definite close, because child does not use these ends of the pipes

        CgiProcess child_cgi = cgi;
        size_t slash = child_cgi.script_path.find_last_of('/');
        if (slash != std::string::npos)
        {
            std::string dir = child_cgi.script_path.substr(0, slash);
            std::string base = child_cgi.script_path.substr(slash + 1);
            if (!dir.empty() && chdir(dir.c_str()) == 0)
            {
                if (!child_cgi.interpreter_path.empty() && child_cgi.interpreter_path[0] != '/')
                {
                    std::string back;
                    size_t i = 0;
                    while (i < dir.size())
                    {
                        while (i < dir.size() && dir[i] == '/')
                            ++i;
                        size_t start = i;
                        while (i < dir.size() && dir[i] != '/')
                            ++i;
                        std::string seg = dir.substr(start, i - start);
                        if (!seg.empty() && seg != ".")
                            back += "../";
                    }
                    std::string interp = child_cgi.interpreter_path;
                    if (interp.compare(0, 2, "./") == 0)
                        interp.erase(0, 2);
                    child_cgi.interpreter_path = back + interp;
                }
                child_cgi.script_path = base;
            }
        }

        char** env  = CgiHandler::envMapToChar(child_cgi.env); //execve expects c style
        char** argv = CgiHandler::buildArgv(child_cgi);       // e.g. "/usr/bin/python3" or ""

        const char* binaryToExec    = child_cgi.interpreter_path.empty() 
                                    ? child_cgi.script_path.c_str() 
                                    : child_cgi.interpreter_path.c_str();

        execve(binaryToExec, argv, env);
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    //Parent Process
    close(parent_to_child[0]); // This FD only used by child to read/stdin from Parent. Parent uses other end of that pipe (write)
    close(child_to_parent[1]); // This FD only used by child to write/stdout to Parent. Parent uses other end of that pipe (reads)
    
    // Safe pipe fds for epollsetup before returning
    cgi.cgi_stdout = child_to_parent[0];   //parent always reads from child
    cgi.cgi_stdin = parent_to_child[1];   // parnent might write to child (Post)

    cgi.pid = pid;
    
    return true; //all good in parent process
}

// Start CGI execution. Register child STDOUT to epoll so Server can read CGI Output.
// If POST: Just register child STDIN to epoll too == meaning both STDOUT and STDIN get registered.
// -> This enables writing to stdin AND reading from stdout simultanesly. (Some scripts require this functionality: Processing Input from stdin while writing to stdout)
void Server::serve_Cgi(Client& cli)
{ 
    cli.buildEnvMap();
    
    if(!CgiHandler::execCgi(cli.cgi)){
        std::cout << "[ERROR] Failed setup and execute CGI script: " << cli.cgi.script_path << std::endl;
        cli.sendErrorResponse(500); 
        return;
    }

    // Muting the Client is needed IF we implement receiving multiple requests on SAME Client fd.
    // Because of pipelining (std Ngnix behaviour) we need to finish cgi BEFORE handeling/answering the next request.
    cli.mute_socket(); // muting means: stop triggering epoll if you receive a Request. NOTE: The HTTP Request wont get lost. Once unmuted, the buffer will hold the waiting request
    cli.cgi.state = CGI_RUNNING;
    cli.cgi.start_time = time(NULL);
    cli._last_activity = timestamp();
    
    //Always register the cgi STDOUT to be received/read (Child writes to Server/Parent)
    if(!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdout, EPOLLIN)){
        std::cout << "[ERROR] Failed to add CGI stdout to epoll for reading: " << cli.cgi.script_path << std::endl;
        cli.cgiFail(500, _cgi_map);
        return;
    }
    std::cout << "[DEBUG] Added CGI stdout to epoll" << std::endl;
    
    if(cli.parser.request.method == "GET"){
        std::cout << "[DEBUG] GET request, closing CGI stdin pipe" << std::endl;
        Server::closeFd(cli.cgi.cgi_stdin); // if GET, Server does not write to child
    }
    // if POST Server must write HTTP Request Body to child
    else if (cli.parser.request.method == "POST"){
        const std::string& body = cli.parser.request.body;
        if (body.empty())
        {
            std::cout << "[DEBUG] POST request with empty body, closing CGI stdin pipe" << std::endl;
            Server::closeFd(cli.cgi.cgi_stdin); // close now: script sees EOF
            return;
        }
        cli.cgi.total_bytes_written = 0;
        if(!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdin, EPOLLOUT)){    //Register the cgi STDIN for epollout, Meaning Parent can write to child
            std::cout << "[ERROR] Failed to add CGI stdin to epoll for writing: " << cli.cgi.script_path << std::endl;
            cli.cgiFail(500, _cgi_map);
            return;
        }
        
        std::cout << "[DEBUG] CGI POST request: Added CGI stdin to epoll" << std::endl;
    }
    std::cout << "[DEBUG] CGI process started with PID: " << cli.cgi.pid << std::endl;
    return;        
}


