#include "t_test.hpp"

// static bool set_nonblocking(int fd) {
//     // 1. Retrieve the existing file status flags
//     int flags = fcntl(fd, F_GETFL, 0);
//     if (flags == -1) {
//         // Error handling (e.g., bad fd)
//         return false;
//     }

//     // 2. Add O_NONBLOCK while preserving existing flags
//     if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
//         return false;
//     }

//     return true;
// }

// called when valid CGI Request is detected in Client::respond() function
// setup pipes, setup child process, update Client CGI Status, return.
bool CgiHandler::startProcess(const HttpRequest& req, Client& cli)
{
    //pipes are uni-directional => Either child OR parent writes to it.
    //Get: Only Child writes Script result to parent. Parent does not write to child. (Parent passed Query to Child via argv[), not via pipe]
    //POST: Both need to write to each other (Parent writes Body to Child, Child writes result back to Parent)
    //I always setup both pipes, because its not much complexity to close unnecesary pipes.
    int child_to_parent[2];  // Child writes -- parent reads CGI Response result //always needed
    int parent_to_child[2]; // Parent writes -- child reads HTTP Body // only needed for POST

    if (pipe(parent_to_child) < 0) return false;
    if (pipe(child_to_parent) < 0) {
        close(parent_to_child[0]); // Closes read end of first pipe
        close(parent_to_child[1]); // Closes write end of first pipe
        return false;
    }
    printf("SETUP PIPES Ready\n");

    pid_t pid = fork();
    if (pid < 0) {
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        return false;
    }

    
    if(pid == 0){//this is the child process. Parent has pid > 0

        
        dup2(child_to_parent[1], STDOUT_FILENO);    //child must always write to pipe
        dup2(parent_to_child[0], STDIN_FILENO);     //direct child stdin to read from parent, in case of GET, stdin will be "ignored": parent closes write end immediatly, does not affect child

        //close all fds the Child will not use anymore
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);

        std::map<std::string, std::string> envMap = CgiHandler::buildEnv(req, cli);  //convert HTTP Request data to env for child use map first. convert to char** for execve() later

        std::cerr << "--- MAP CGI Environment Variables (" << envMap.size() << ") ---" << std::endl;
        for (std::map<std::string, std::string>::const_iterator it = envMap.begin(); it != envMap.end(); ++it) {
            std::cerr << it->first << "=" << it->second << std::endl;
        }
        std::cerr << "------------------------------------------" << std::endl;

        char** env  = envMapToChar(envMap); //execve expects c style
        char** argv = buildArgv(cli);// e.g. "/usr/bin/python3" or ""

        // Using a standard loop
        std::cerr << "--- Formatted char** env ---" << std::endl;
        for (size_t i = 0; env && env[i] != NULL; ++i) {
            std::cerr << "[" << i << "] " << env[i] << std::endl;
        }
        std::cerr << "----------------------------" << std::endl;    


        const char* binaryToExec = cli.cgiState.interpreter_path.empty() ? cli.cgiState.script_path.c_str() : cli.cgiState.interpreter_path.c_str();

        execve(binaryToExec, argv, env);
        perror("execve");
        (void)argv;
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    ///// This is the parent!

    
    close(child_to_parent[1]); close(parent_to_child[0]); //close fd the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)
    
    // Set parent pipe ends to NON-BLOCKING
    // set_nonblocking(parent_to_child[1]);
    // set_nonblocking(child_to_parent[0]);

    // Decide if parent_to_child[1] needs to be open. (Parent must write req.body to child in case of HTTP POST Request)
    if (req.method == "POST" && !req.body.empty()) {
        cli.cgiState.parent_out = parent_to_child[1];
        //client._state = CGI_WRITING;
    } else {
        close(parent_to_child[1]); // Immediately signal EOF to child if GET/empty
        cli.cgiState.parent_out = -1;
        //client._state = CGI_READING;
    }

    // define cgiState in Client
    cli.cgiState.is_active = true;
    cli.cgiState.pid = pid;
    cli.cgiState.parent_in = child_to_parent[0];
    //clock_gettime(CLOCK_MONOTONIC, &client.cgiState.start_time);
    // client.cgiState.body_to_write = req.body;
    // client.cgiState.raw_output.clear();
    // client.cgiState.body_written = 0;


     //Writing to child
    if (req.method == "POST" && !req.body.empty()) {
        write(fd_parent[1], req.body.data(), req.body.size());    //data is send to parent_pipe and gets stored in kernel buffer until the Child(execve) reads the data from it! Child/Scripts is stuck reading until the parent closes the write end of the parent_pipe
    }
    
    //Closing write end from parent pipe. Signals EOF to child reading from the pipe (fd_parent[0]/stdin)
    //POST: Body has already been sent // GET: 0 bytes read, just continiues
    close(fd_parent[1]);

    // 4. Always read stdout the same way
    //std::string cgi_output = readcgiState.output(fd_child[0]);

    close(fd_child[0]);

    int	status = 0;
    waitpid(pid, &status, 0);


    /*
    Important: Always check WIFEXITED(status) before calling WEXITSTATUS(status). 
    WEXITSTATUS is only reliable if Pocess was not terminated by an unhandeled signal.
    If the process was terminated by an unhandled signal (such as a segfault or abort), 
    WEXITSTATUS returns garbage data.
    */

    // if (WIFEXITED(status)) //true (non-zero) if Child ended normally (no unhandeled signal (e.g., SIGSEGV, SIGKILL))
    // { 
    //     int exit_code = WEXITSTATUS(status);

    //     if (exit_code == 127){ // execve failed, reason not important
    //         return http_error_response(502);
    //     } 
    //     else if (exit_code != 0){ //Script Process crashed, exit code != 0
    //         return http_error_response(502);
    //     }
    // }
    // else if (WIFSIGNALED(status))
    // {
    //     // Child was killed by a signal (e.g., SIGSEGV, SIGKILL)
    //     int term_sig = WTERMSIG(status);
    //     std::cerr << "CGI process terminated by signal: " << term_sig << "\n";
    // }

    // // CgiHandler::CgiResponse cgi_response;
    // // if(!CgiHandler::parseCgiOutput(cgi_output, cgi_response))
    // //     return http_error_response(502);

    // // return CgiHandler::CgiToHttpResponse(cgi_response);

    return true;
}


// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
// Populates cli.cgiState.script_path and cli.cgiState.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
int CgiHandler::validateCgiFiles(Client& cli){

    const HttpRequest& req = cli.parser.req_;
    const ServerBlock& srv = cli.serverBlock;   //to discuss if useful to store within a file struct inside Client struct
    const LocationBlock* loc;                   //to discuss if useful to store within a file struct inside Client struct
    
    // Find the Script absolute Path: root + Uri
    //get root:
    // Locate the location block handling this URI to check root
    loc = findMatchingLocation(srv, req.uri.path);
    if (!loc) {
        printf("Error validateCgiFiles: no location block match inside validate CGI files");
        return 404;
    }
    if(srv.root.empty() && loc->root.empty()){
        printf("Error validateCgiFiles: No root given for server nor location block");
        return 500; //Server misonfiguration: Server OR location need a root!
    }
    std::string root = getroot(*loc, srv);
    
    //found script path:
    cli.cgiState.script_path = root + cli.parser.req_.uri.path;

    //std::cout <<"checkextension "<< checkextension(cli.cgiState.script_path, ".py")<< std::endl;
    std::cout << "script_path: " << cli.cgiState.script_path << std::endl;
    std::cout << "loc->cgiPath: " << loc->cgiPath << std::endl;
    //loc->cgiPath exists, if location block in configfile had a member like this
    //check Script file and if interpreter given by loc->cgiPath exists
    if(checkextension(cli.cgiState.script_path, ".py")){
        std::cout << "inside .py check file" << std::endl;
        if(loc->cgiPath.empty())
            return 500; //no path given to interpreter, host fault (Misconfiguration)
        if (access(loc->cgiPath.c_str(), X_OK) != 0) //Interpreter MUST exist and be executable
            return 500; //host fault (Misconfiguration)
        // The script itself only needs read (-r) permissions because the interpreter reads it
        if (access(cli.cgiState.script_path.c_str(), R_OK) != 0)
            return 403; // Forbidden: script cannot be read
        cli.cgiState.interpreter_path = loc->cgiPath; //overwrites initial "" state
    }
    else { //is binary with .cgi extension because of previous isCgi check
        if (access(cli.cgiState.script_path.c_str(),R_OK | X_OK) != 0)
            return 403; // Forbidden, server understands, but refuses request
        cli.cgiState.interpreter_path = ""; //no interpreter needed
    }
    return 200;
}

