#include "../include/Client.hpp"
#include "../include/ConfigParser.hpp"


//static bool checkextension(const std::string& path, const std::string& ext);


// void Client::cgi_completion(int status) {
//     if(WIFEXITED(status))
//     { 
//         // child finished normally (exit() or return from main())
//         int exit_code = WEXITSTATUS(status);
        
//         if (exit_code == 0)
//         {   
//             // Child returned 0
//             // Success! The script finished normally and returned 0.
//             std::cout << "[DEBUG] CGI exited successfully." << std::endl;
//             Client::handle_cgi_response(); //result > 0 and exit_code == 0: Success! Parse the _cgi.raw_output and send the 200 OK response.
//             return;
//         } 
//         else
//         {   
//             // Child returned an error code
//             std::cout << "[ERROR] CGI script exited with error code: " << exit_code << std::endl;
//             sendErrorResponse(500); //result > 0 and exit_code != 0: Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
//             return;
//         }
//     } 
//     else if (WIFSIGNALED(status)) 
//     { 
//         // child finished due to signal
//         int sig = WTERMSIG(status);
//         std::cout << "[DEBUG] CGI crashed due to signal: " << sig << std::endl;
//         sendErrorResponse(500);  //WIFSIGNALED: Script crashed from a signal. Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
//     }
//     else
//     {
//         // result <= 0. waitpid() failed, returned an unexpected value, or the process tracking broke down entirely
//         // technically, you could also check for WIFSTOPPED and WIFCONTINUED, but those are less common in this context. If this happens, just handle it as an error (last else case) and send a 500 Internal Server Error to the client.
//         std::cout << "[ERROR] CGI failed or waitpid error." << std::endl;
//         sendErrorResponse(502); // 502 for gateway/process communication failures (waitpid errors). The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
//     }
// }

/*
 * read bytes into _cgi.raw_output until EOF or EAGAIN.
 * fd = _cgi.cgi_stdout (read end) is registered for EPOLLIN and gets triggered when the CGI child process writes its output to the write end of that pipe.
 * This function reads the output from the pipe and stores it in _cgi.raw_output, then parses it into _cgi.cgi_response. 
 * Because the pipe is non-blocking: 
    * If there is currently nothing to read() (but no EOF or error was sent), read() returns -1 and sets errno to EAGAIN or EWOULDBLOCK.
    * This function returns to epollwait() loop, and program only returns here when the fd gets triggered again.
 * When the CGI response is fully read and parsed, it gets stored as a HTTP response inside the CLient Struct,
   -> Then the Client FD gets registered for EPOLLOUT. ALL WITHIN THIS FUNCTION!
 * Eventually, this function will ALWAYS set the Client FD to EPOLLOUT so that the HTTP response can be sent to the client, even when error occurs.
 * Waitpid inside this function is for testing only\
 * Info: Default capacity of a linux pipe (=kernel buffer) is 65,536 bytes. read() takes up to the exact size of the destination buffer you pass to it.
 *  -> So looping read() ist the best solution. The bytes inside the kerne buffer are read in chunks
// */
// void Client::readCgi()
// {
//     char    buffer[4096]; // Read in chunks of 4 KB
//     ssize_t bytes_read;

//     if (_cgi.cgi_stdout == -1)
//     return;

//     // std::cout << "[DEBUG] Reading from CGI child process (fd: " << _cgi.cgi_stdout << ")..." << std::endl;
//     //int flags = fcntl(fd, F_GETFL);

//     while(true)
//     {
//         bytes_read = read(_cgi.cgi_stdout, buffer, sizeof(buffer));
        
//         // Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
//         if(bytes_read > 0)
//         {
//             _cgi.raw_output.append(buffer, static_cast<size_t>(bytes_read));
//         }
//         // EOF reached, child closed write end of pipe
//         else if(bytes_read == 0)
//         {
//             // std::cout << "[DEBUG] read() returned 0 bytes (EOF)" << std::endl;
//             // Unregister the pipe from epoll (epoll_ctl(..., EPOLL_CTL_DEL, ...)).
//             close(_cgi.cgi_stdout);
//             _cgi.cgi_stdout = -1;

//             int status = 0;
//             pid_t result;
//             result = waitpid(_cgi.pid, &status, WNOHANG);   //does not wait, it checks the childs status and returns immediately.
            
//             if(result > 0){
//                 _cgi.is_active = false;
//                 std::cout << "[DEBUG] CGI child process finished." << std::endl;
//                 cgi_completion(status);
//                 return;
//             }
//             else if (result < 0){
//                 _cgi.is_active = false;
//                 std::cerr << "[ERROR] waitpid() failed with error: " << strerror(errno) << std::endl;
//                 sendErrorResponse(502); // // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
//                 break;
//             }
//             else if (result == 0){
//                 _cgi.is_active = true;
//                 std::cout << "[DEBUG] CGI child process closed its write end of the pipe but is still running." << std::endl;
//                 sleep(1);
//                 result = waitpid(_cgi.pid, &status, WNOHANG);
//                 if(result > 0){
//                     _cgi.is_active = false;
//                     std::cout << "[DEBUG] CGI child process finished." << std::endl;
//                     cgi_completion(status);
//                 }
//                 // set status to 500 Internal Server Error, because the child should have exited after closing its write end of the pipe. But we can still parse the output we have.
//                 // sendErrorResponse(500);
//                 // break;
//                 return;
//             }
//         }
//         else if(bytes_read < 0)
//         {
//             if(errno == EAGAIN || errno == EWOULDBLOCK)// No more data to read at the moment, return and wait for the next epoll event
//             {
//                 std::cout << "[DEBUG] No more data available right now for CGI pipe." << std::endl;
//                 return; 
//             }
//             else
//             {
//                 // An actual error occurred during read()
//                 std::cerr << "[ERROR] read() failed with error: " << strerror(errno) << std::endl;
//                 sendErrorResponse(502); // _client.sendErrorResponse(502); // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
//                 break;
//             }
//         }
//     }
//     std::cout << "[DEBUG] Finished readCgi() Raw Output: " << _cgi.raw_output << std::endl;
//     //send_response(*this, _cgi.cgi_response.cgi_statusCode); //send HTTP Response to client
// }




/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function can be called from runCGI() on the first attenpt to write the body, 
 * OR from the epoll event loop when the pipe is ready for writing (EPOLLOUT).
 * write function closes fd if body is empty or fully written.
// */
// void Client::writeCgi(){
//     // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
//     // HTTP Request Headers have been passed to Child via envMap
//     if (this->_cgi.cgi_stdin == -1) {
//         return;
//     }
//     while (_cgi.bytes_left > 0) {
//         ssize_t written = write(
//                 _cgi.cgi_stdin,
//                 _cgi.body_to_write + _cgi.total_bytes_written,
//                 _cgi.bytes_left
//             );
//         if (written > 0){
//             _cgi.bytes_left -= written;
//             _cgi.total_bytes_written += written;
//             continue;
//         }
//         else if (written == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
//             return;
//         }
//         //cleanupcgi
//         _cgi.error = true;
//         Client::sendErrorResponse(500); //send 500 Internal Server Error to client because the CGI process could not be written to
//         return; //will return to epoll loop or runCgi function if this is the first attempt to write to child
//     }
//     // Everything was written.
//     closeCgiWritePipe();
// }

// void Client::closeCgiWritePipe() {
//     //close cgi_stdin pipe, delete their epoll
//     //closing pipe meand Child has complete input and can now run.
//     //function needs to return safely
//     if (_cgi.cgi_stdin != -1) {
//         close(_cgi.cgi_stdin);
//         _cgi.cgi_stdin = -1;
//     }
//     //unregister cgi_stdin from epoll (EPOLL_CTL_DEL) if it was registered. 
// }

// /*
//     * fork process, setup pipes
//     * set pipes to non-blocking
//     * register cgi_stdout for EPOLLIN (always need to read childs output
//     * For POST, immediately attempt one nonblocking write to cgi_stdin.
//     * If everything was written or GET, close cgi_stdin immediately.
//     * If write() returns EAGAIN / only partially writes, then register cgi_stdin for EPOLLOUT
//     * Return to the event loop.

// */
// void Client::runCgi()
// { 
//     //Setup pipes, fork(), and execve()
//     if(!CgiHandler::execCgi(_cgi, *this)){
//         //This is the parent process basically directly after fork()
//         sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be started
//         //cleanupcgi
//         return;
//     }

//     /* 🚧   activate later in real program 🚧 
    
//     //Always set nonblocking
//     set_nonblocking(cli.CgiProcess.cgi_stdin);
//     set_nonblocking(cli.CgiProcess.cgi_stdout);
    
//     //Setup epoll for READING output
//     add_to_epoll(cli.CgiProcess.cgi_stdout, EPOLLIN);
    
//     //server.active_cgi_clients.push_back(&cli); // Maybe For Fast (timeout) tracking with direct pointer access: std::list<Client*> active_cgi_clients;
    
//         if(cli.getParser()._req.method == "GET"){
//         close(parent_to_child[1]); // Parent does not write to child
//         _cgi.cgi_stdin = -1;
//     }
//     else
//     */
//     if(parser.request.method == "POST"){  
//         // std::cout << "[DEBUG] First attempt to write HTTP Request body to CGI child process (fd: " << std::endl;
//         _cgi.body_to_write = parser.request.body.data();
//         _cgi.bytes_left = parser.request.body.size();
//         _cgi.total_bytes_written = 0;
//         Client::writeCgi();             //first attempt to write the body to the child process. If the pipe is full, this function will return and wait for the next epoll event to write more.
//         if (_cgi.bytes_left > 0 && _cgi.error == false) {
//             std::cout << "[DEBUG] HttpRequest body not fully written to Child. Need to register fd for epollout!"<< std::endl;
//             //epoll_add(_cgi.parent_out, EPOLLOUT);
//         }
//         else if (_cgi.error == true)
//             return;
//     }
//     else{
//         std::cout << "[DEBUG] GET request, no body to write to CGI child process." << std::endl;
//         closeCgiWritePipe(); //close the write end if GET request
//     }
//     std::cout << "[DEBUG] Finished writing to CGI child process (fd: " << _cgi.cgi_stdin << ")." << std::endl;
    
//     Client::readCgi(); //in real program return without calling read. It will get called automatically when epoll gets triggerd

//     return;        
// }

/// no class assigned yet
// static bool checkextension(const std::string& path, const std::string& ext){

//     if (path.length() >= ext.length())
//     {
//         if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
//             return true;
//     }
//     return false;       
// }
// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
// Populates cli.CgiProcess.script_path and cli.CgiProcess.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
// called from respond() to check extensions
// int Client::checkCgiRequest(const LocationBlock* loc){
    
//     _cgi.script_path = _targetPath; //resolved by get_target_path() and inspect_target() before this function is called
    
//     const std::string ext = ".py";
//     if (checkextension(_cgi.script_path, ".py")){
//         //std::cout << "inside .py check file" << std::endl;
//         if(loc->cgiPath.empty())                        // Interpreter Path MUST be specified in locBLock for .py scripts
//             return 500;                                 // Misconfiguration
//         if (access(loc->cgiPath.c_str(), X_OK) != 0)    // Interpreter File MUST exist and be executable
//             return 500;                                 //host fault (Misconfiguration)
//         if (access(_cgi.script_path.c_str(), R_OK) != 0)    // The script File only needs read (-r) permissions because the interpreter reads it
//             return 403;                                 // Forbidden: script cannot be read
//         _cgi.interpreter_path = loc->cgiPath;       // overwrites save for exec, otherwise empty string
//     }
//     else if (checkextension(_cgi.script_path, ".cgi")){
//         if (access(_cgi.script_path.c_str(),R_OK | X_OK) != 0) //Binary script must have read and execute permissions
//             return 403;                                            // Forbidden, server understands, but refuses request
//         _cgi.interpreter_path = "";                        //no interpreter needed
//     }
//     else
//         return 0; //not a cgi request, no .py or .cgi extension

//     return 200;
// }

// ════════════════════════════════════════════════════════════════════════
// This function ensures that the root path of a location block does not redundantly include the location's path.
// For example, if a location block has a path of "/cgi-bin" and a root of "/var/www/cgi-bin", this function will return "/var/www" as the clean root.
// ════════════════════════════════════════════════════════════════════════
const std::string get_cleanLocationRoot(const LocationBlock& loc){

    // Only call this function if loc has a root
    // Assume following logic with all paths are normalized and every location has a path.
    // In your configuration syntax (borrowed from Nginx): every location block must have a path
    std::string cleanRoot = loc.root;

    // Check if root ends with loc->path (e.g. "/var/www/cgi-bin" and "/cgi-bin") And erase the location path from the root
    if(loc.path != "/" &&
        cleanRoot.length() >= loc.path.length() &&
        cleanRoot.compare(cleanRoot.length() - loc.path.length(), loc.path.length(), loc.path) == 0) //With paths normalized to start with / and end without /, Because your normalizer guarantees loc->path starts with / (i.e. "/bin"), "/var/www/cabin" does not end with "/bin" (cabin $\neq$ /bin).
    {
       cleanRoot.erase(cleanRoot.length() - loc.path.length());
    }
    return cleanRoot;
}


////Client public functions

// ════════════════════════════════════════════════════════════════════════
// This function resolves the full disk path of the requested resource based on the location block and server block configuration.
// ════════════════════════════════════════════════════════════════════════
bool Client::get_target_path(const LocationBlock* loc)
{
    //need to check for root in ServerBlock and LocationBlock. If both are empty, return 500 server misconfiguration error

    if(loc && !loc->root.empty()){
        const std::string cleanRoot = get_cleanLocationRoot(*loc); //can take server root if loc has no root
        this->_targetPath = cleanRoot + parser.request.path;
        // std::cout << "[DEBUG] Found location root: " << cleanRoot << std::endl;
        return true;
    }
    if(!this->_serverBlock->root.empty()){
        //No loc root, but server root exists
        this->_targetPath = this->_serverBlock->root + this->parser.request.path;
        // std::cout << "[DEBUG] Found Server root: " << this->_serverBlock->root << std::endl;
        return true;
    }
    std::cout << "[ERROR] Error get_target_path: No root given for server nor location block" << std::endl;
    return false; //500s erver misonfiguration: Server OR location need a root!
}




bool Client::is_method_allowed(const LocationBlock* loc)
{
    // No matching location -> use server/default behavior.
    // Adjust this depending on how your default location is represented.
    // std::cout << "[DEBUG] Inside is_method_allowed" << std::endl;
    // std::cout << "[DEBUG] Location pointer is " << loc << std::endl;

    const std::vector<std::string>* allowed_methods = NULL;

    // 1. If location exists and defines its own methods, use them
    if (loc != NULL && !loc->allowed_methods.empty()) {
        allowed_methods = &loc->allowed_methods;
    }
    // 2. Otherwise check serverblock for default methods
    else if (!_serverBlock->defaultMethods.empty()) { //check not necesary: cli.serverBlock != nullptr && 
        // std::cout << "[DEBUG] Using server methods from server block" << std::endl;
        allowed_methods = &this->_serverBlock->defaultMethods;
    }
    // 3. Still no allowed methods found
    if (allowed_methods == NULL) {
        // std::cout << "[DEBUG] No allowed methods found in location or server block. Defaulting to allow GET." << std::endl;
        // std::cout << "[DEBUG] Compare is request method == \"GET\". Bool: " << (this->parser.request.method == "GET") << std::endl;
        return this->parser.request.method == "GET"; // Default to allowing GET if no methods are specified
    }

    // Check if the requested method exists in the resolved allowed list
    std::vector<std::string>::const_iterator it = std::find(
        allowed_methods->begin(),
        allowed_methods->end(),
        this->parser.request.method
    ); 
    // std::cout << "[DEBUG] Method " << this->parser.request.method << " is " << (it != allowed_methods->end() ? "allowed" : "not allowed") << std::endl;
    return it != allowed_methods->end(); //true if method is allowed, false otherwise
}


// ════════════════════════════════════════════════════════════════════════
// This function checks if the Host header in the HTTP request matches any server block for the given port.
// If no match is foind, it defaults to the first server block for that port.
// ════════════════════════════════════════════════════════════════════════
bool Client::virtual_hosting(){

    std::string hostname = parser.get_hostname();
    if(hostname.empty()){
    std::cout << "HOST HEADER ERROR" << std::endl;
    return false;
    // parsing abbrechen, need to set parser state,
    }

    const ServerBlock* matching =  _config.matchServer(hostname, _server_port);

    if (matching != NULL){
        std::cout << "[DEBUG] Found matching server block for hostname: " << hostname << std::endl;
        _serverBlock = matching;
    }
    else
        std::cout << "[DEBUG] No matching server block for hostname: " << hostname << ". Using default server block for port: " << _server_port << std::endl;
  
    parser.maxBodySize = _serverBlock->client_max_body_size;
    return true;
}

static timespec timestamp()
{
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts;
}

Client::Client(int fd, int port, const ConfigParser& ConfigFile)
        : 
        _client_fd(fd),
        keep_alive(true),
        _last_activity(timestamp()),
        _server_port(port),
        _serverBlock(NULL),			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
        _config(ConfigFile)
    {
        out_buffer[0] = '\0';
    }