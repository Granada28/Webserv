#include "../../include/cgi.hpp"

void CgiHandler::runCGI(Client& cli)
{
    //Setup pipes, fork(), and execve()
    int exitcode = CgiHandler::execCgi(cli);

    //CgiHandler::epollSetupCGI(cli); // 🚧   activate later in real program 🚧 

    //This is the parent process basically directly after fork()
    if(exitcode != 0){ // 🚧  Only for testing, check pid when readCgi() is triggered in epolleventloop
	    std::cout << "syscall errors in parent process"<< std::endl;
    }
    //🚧  Testing Child Process with waitpid, dont do this in real webserv!
    if(test_waitpid(cli) != 0)
        return;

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

//called from respond() to check extensions
bool CgiHandler::isCgiRequest(const std::string& path){
    const std::string ext = ".py";

    if (checkextension(path, ".py") || checkextension(path, ".cgi")){
        return true;
    }
    return false;
}