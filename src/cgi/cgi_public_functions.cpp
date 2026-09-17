#include "../../include/cgi.hpp"

static bool set_nonblocking(int fd) {
    // 1. Retrieve the existing file status flags
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        // Error handling (e.g., bad fd)
        return false;
    }

    // 2. Add O_NONBLOCK while preserving existing flags
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        return false;
    }

    return true;
}

// called when valid CGI Request is detected in Client::respond() function
// setup pipes, setup child process, update Client CGI Status, return.
bool CgiHandler::startProcess(const HttpRequest& req, const Client& client)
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

        std::map<std::string, std::string> envMap = CgiHandler::buildEnv(req);  //convert HTTP Request data to env for child use map first. convert to char** for execve() later

        char** env  = envMapToChar(envMap); //execve expects c style
        char** argv = buildArgv(client.parser., interpreterPath); // e.g. "/usr/bin/python3" or ""

        const char* binaryToExec = interpreterPath.empty() ? scriptAbsolutePath.c_str() : interpreterPath.c_str();

        execve("path to script file on disk", argv, env);
        perror("execve");
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    ///// This is the parent!

    
    close(child_to_parent[1]); close(parent_to_child[0]); //close fd the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)
    
    // Set parent pipe ends to NON-BLOCKING
    set_nonblocking(parent_to_child[1]);
    set_nonblocking(child_to_parent[0]);

    // Decide if parent_to_child[1] needs to be open. (Parent must write req.body to child in case of HTTP POST Request)
    if (req.method == "POST" && !req.body.empty()) {
        client.cgiState.parent_out = parent_to_child[1];
        client._state = CGI_WRITING;
    } else {
        close(parent_to_child[1]); // Immediately signal EOF to child if GET/empty
        client.cgiState.parent_out = -1;
        client._state = CGI_READING;
    }

    // define cgiState in Client
    client.cgiState.is_active = true;
    client.cgiState.pid = pid;
    client.cgiState.parent_in = child_to_parent[0];
    clock_gettime(CLOCK_MONOTONIC, &client.cgiState.start_time);
    // client.cgiState.body_to_write = req.body;
    // client.cgiState.raw_output.clear();
    // client.cgiState.body_written = 0;

    return true;
}


// called if isCgiRequest is true
// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
CgiHandler::validateCgiFiles(const std::string& fullpath, const Client& cli){

}

//called from respond() to check extensions
bool CgiHandler::isCgiRequest(const std::string& fullPath){
    const std::string ext = ".py";
    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;       
}