#include "../../include/cgi.hpp"
#include <cstdio>
#include <cstring>

static bool set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        return false;
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        return false;
    return true;
}

// called when valid CGI Request is detected in Server::respond()
// setup pipes, setup child process, update Client CGI Status, return.
// NOTE: Client& must be non-const so we can update cgiState.
// TODO (Dev 3): fill in script path from loc.cgi_pass / loc.cgi_ext
bool CgiHandler::startProcess(const HttpRequest& req, const Client& clientConst)
{
    // Cast away const — startProcess must mutate Client's cgiState.
    // This is intentional: the const in the signature is a placeholder
    // until Dev 3 changes the signature to Client& (non-const).
    Client& client = const_cast<Client&>(clientConst);

    //pipes are uni-directional
    int child_to_parent[2];  // Child writes result -> parent reads
    int parent_to_child[2]; // Parent writes body -> child reads (POST only)

    if (pipe(parent_to_child) < 0) return false;
    if (pipe(child_to_parent) < 0) {
        close(parent_to_child[0]);
        close(parent_to_child[1]);
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        return false;
    }

    if (pid == 0) { // Child process

        dup2(child_to_parent[1], STDOUT_FILENO);
        dup2(parent_to_child[0], STDIN_FILENO);

        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);

        std::map<std::string, std::string> envMap = CgiHandler::buildEnv(req);
        char** env = envMapToChar(envMap);

        // TODO (Dev 3): get scriptPath and interpreterPath from Client's _location_block
        // For now use placeholders so the code compiles.
        const std::string scriptPath      = ""; // client._location_block->cgi_pass
        const std::string interpreterPath = ""; // client._location_block->cgi_ext -> find interpreter

        char** argv = buildArgv(scriptPath, interpreterPath);
        const char* binaryToExec = interpreterPath.empty()
            ? scriptPath.c_str()
            : interpreterPath.c_str();

        execve(binaryToExec, argv, env);
        std::perror("execve");
        _exit(127);
    }

    // Parent
    close(child_to_parent[1]);
    close(parent_to_child[0]);

    set_nonblocking(parent_to_child[1]);
    set_nonblocking(child_to_parent[0]);

    if (req.method == "POST" && !req.body.empty()) {
        client.cgiState.parent_out = parent_to_child[1];
        client._state = CGI_WRITING;
    } else {
        close(parent_to_child[1]);
        client.cgiState.parent_out = -1;
        client._state = CGI_READING;
    }

    client.cgiState.is_active  = true;
    client.cgiState.pid        = pid;
    client.cgiState.parent_in  = child_to_parent[0];
    clock_gettime(CLOCK_MONOTONIC, &client.cgiState.start_time);

    return true;
}


// called if isCgiRequest() returns true
// Checks interpreter exists with -x permission, script has -r permission
// TODO (Dev 3): implement actual access() / stat() checks
bool CgiHandler::validateCgiFiles(std::string& fullpath, const Client& cli)
{
    (void)fullpath;
    (void)cli;
    return true; // stub — Dev 3 will implement
}

// called from respond() to check file extension against configured cgi_ext
// TODO (Dev 3): use cli._location_block->cgi_ext instead of hardcoded ".py"
bool CgiHandler::isCgiRequest(const std::string& fullPath)
{
    const std::string ext = ".py";
    if (fullPath.length() >= ext.length())
    {
        if (fullPath.compare(fullPath.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;
}