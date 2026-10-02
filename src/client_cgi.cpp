#include "Client.hpp"
#include "ConfigParser.hpp"
#include "Server.hpp"

# include <sys/epoll.h>
static bool add_to_epoll(const int& epoll_fd, const int& fd, uint32_t events);
static bool set_nonblocking(const int& fd);


void Client::readCgi_child_finished(int status) {
    if(WIFEXITED(status))
    { 
        // child finished normally (exit() or return from main())
        int exit_code = WEXITSTATUS(status);
        
        if (exit_code == 0)
        {   
            // Child returned 0
            // Success! The script finished normally and returned 0.
            std::cout << "[DEBUG] CGI exited successfully." << std::endl;
            Client::create_cgi_response(); //result > 0 and exit_code == 0: Success! Parse the _cgi.raw_output and send the 200 OK response.
            return;
        } 
        else
        {   
            // Child returned an error code
            _cgi.state = CGI_ERROR;
            _statusCode = 500;
            std::cout << "[ERROR] CGI script exited with error code: " << exit_code << std::endl;
            sendErrorResponse(500); //result > 0 and exit_code != 0: Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
            return;
        }
    } 
    else if (WIFSIGNALED(status)) 
    { 
        // child finished due to signal
        _cgi.state = CGI_ERROR;
        _statusCode = 500; 
        int sig = WTERMSIG(status);
        std::cout << "[ERROR] CGI crashed due to signal: " << sig << std::endl;
        sendErrorResponse(500);  //WIFSIGNALED: Script crashed from a signal. Script itself experienced an internal software fault while trying to execute. = 500 Internal Server Error
    }
    else
    {
        // result <= 0. waitpid() failed, returned an unexpected value, or the process tracking broke down entirely
        // technically, you could also check for WIFSTOPPED and WIFCONTINUED, but those are less common in this context. If this happens, just handle it as an error (last else case) and send a 500 Internal Server Error to the client.
        _cgi.state = CGI_ERROR;
        _statusCode = 502;
        std::cout << "[ERROR] CGI failed or waitpid error." << std::endl;
        sendErrorResponse(502); // 502 for gateway/process communication failures (waitpid errors). The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
    }
}



void Client::readCgi_eof_reached(std::map<int, Client>& _client_map) {
    // std::cout << "[DEBUG] read() returned 0 bytes (EOF)" << std::endl;
    // Unregister the pipe from epoll (epoll_ctl(..., EPOLL_CTL_DEL, ...)).
    (void)_client_map; // Avoid unused parameter warning
    std::cout << "[DEBUG] CGI child process finished." << std::endl;
    close(_cgi.cgi_stdout);
    _cgi.cgi_stdout = -1;

    int status = 0;
    pid_t result;
    result = waitpid(_cgi.pid, &status, WNOHANG);   //does not wait, it checks the childs status and returns immediately.
    
    if(result > 0){
        _cgi.state = CGI_COMPLETE;
        std::cout << "[DEBUG] CGI child process finished." << std::endl;
        //_client_map.erase(this->_cgi.cgi_stdout);
        Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdout);
        readCgi_child_finished(status);
        return;
    }
    else if (result < 0){
        _cgi.state = CGI_ERROR;
        std::cerr << "[ERROR] waitpid() failed with error: " << strerror(errno) << std::endl;
        _statusCode = 502;
        //_client_map.erase(this->_cgi.cgi_stdout);
        Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdout);
        sendErrorResponse(502); // // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
    }
    else if (result == 0){ //NEED TO RETHINK THIS. If the child is still running, we should not send a response yet. Need to tell the server to keep monitoring the child process until it finishes. Maybe set a flag in the Client struct to indicate that the CGI process is still running, and check that flag in the main event loop.
        _cgi.state = CGI_WAITING_CHILD_EXIT;
        std::cout << "[DEBUG] CGI child process closed its write end of the pipe but is still running." << std::endl;
        sleep(1);
        result = waitpid(_cgi.pid, &status, WNOHANG);
        if(result > 0){
            _cgi.state = CGI_COMPLETE;
            std::cout << "[DEBUG] CGI child process finished." << std::endl;
            readCgi_child_finished(status);
        }
    }
}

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
*/
void Client::readCgi(std::map<int, Client>& _client_map)
{
    char    buffer[4096]; // Read in chunks of 4 KB
    ssize_t  bytes_read;
    // std::cout << "[DEBUG] readCgi() called for client fd: " << _client_fd << std::endl;
    // exit(0); // For testing, exit after reading the CGI output. In production, you would return to the event loop.
    if (_cgi.cgi_stdout == -1){
        return;
    }

    while(true){
        bytes_read = read(_cgi.cgi_stdout, buffer, sizeof(buffer));
        
        // Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
        if (bytes_read > 0)
        {
            size_t n = static_cast<size_t>(bytes_read);

            _cgi.raw_output.append(buffer, n);
            _cgi.total_bytes_read += n;

            if (_cgi.total_bytes_read > MAX_CGI_OUTPUT){
                _cgi.state = CGI_ERROR;
                std::cerr << "[ERROR] CGI output exceeded maximum allowed size of " << MAX_CGI_OUTPUT << " bytes." << std::endl;
                Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdout);
                //_client_map.erase(this->_cgi.cgi_stdout); // Remove client from map to prevent further processing
                sendErrorResponse(500); // 500 Internal Server Error for exceeding output size
                break;
            }
        }
        // EOF reached, child closed write end of pipe
        else if (bytes_read == 0){
            this->readCgi_eof_reached(_client_map);
            return;
        }
        else { //(bytes_read < 0)
            if (errno == EAGAIN || errno == EWOULDBLOCK){// No more data to read at the moment, return and wait for the next epoll event
                std::cout << "[DEBUG] No more data available right now for CGI pipe." << std::endl;
                return;
            }
            else{
                // An actual error occurred during read()
                _cgi.state = CGI_ERROR;
                std::cerr << "[ERROR] readCgi() failed with error: " << strerror(errno) << std::endl;
                //_client_map.erase(this->_cgi.cgi_stdout);
                Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdout);
                sendErrorResponse(502); // _client.sendErrorResponse(502); // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
                break;
            }
        }
    }
    std::cout << "[DEBUG] Finished readCgi() Raw Output: " << _cgi.raw_output << std::endl;
    //send_response(*this, _cgi.cgi_response.cgi_statusCode); //send HTTP Response to client
}



void Client::closeCgiWritePipe() {
    //close cgi_stdin pipe, delete their epoll
    //closing pipe meand Child has complete input and can now run.
    //function needs to return safely
    if (_cgi.cgi_stdin != -1) {
        close(_cgi.cgi_stdin);
        _cgi.cgi_stdin = -1;
    }
    //unregister cgi_stdin from epoll (EPOLL_CTL_DEL) if it was registered. 
}

/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function can be called from runCGI() on the first attenpt to write the body, 
 * OR from the epoll event loop when the pipe is ready for writing (EPOLLOUT).
 * write function closes fd if body is empty or fully written.
*/
void Client::writeCgi( std::map<int, Client>& _client_map) {
    // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
    // HTTP Request Headers have been passed to Child via envMap
    if (this->_cgi.cgi_stdin == -1) {
        return;
    }
    while (_cgi.bytes_left > 0) {
        ssize_t written = write(
                _cgi.cgi_stdin,
                _cgi.body_to_write + _cgi.total_bytes_written,
                _cgi.bytes_left
            );
        if (written > 0){
            _cgi.bytes_left -= written;
            _cgi.total_bytes_written += written;
            continue;
        }
        else if (written == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return;
        }
        //cleanupcgi
        _cgi.state = CGI_ERROR;
        Client::sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be written to
        return; //will return to epoll loop or runCgi function if this is the first attempt to write to child
    }
    // Everything was written.
    _client_map.erase(this->_cgi.cgi_stdin);
    Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdin);
    closeCgiWritePipe();
}


/// no class assigned yet
static bool checkextension(const std::string& path, const std::string& ext){

    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;       
}

// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
// Populates cli.CgiProcess.script_path and cli.CgiProcess.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
// called from respond() to check extensions
void Client::static_or_cgi(const LocationBlock* loc){
    
    _cgi.script_path = _targetPath; //resolved by get_target_path() and resolve_target() before this function is called
    
    if (checkextension(_cgi.script_path, ".py")){
        
        if(loc->cgiPath.empty()){                               // Interpreter Path MUST be specified in locBLock for .py scripts
            _statusCode = 500;                                  //send 500 Internal Server Error to client because the CGI process could not be started
        }
        else if (access(loc->cgiPath.c_str(), X_OK) != 0){           // Interpreter File MUST exist and be executable                            
            _statusCode = 500;                                  // host fault (Misconfiguration)
        }
        else if (access(_cgi.script_path.c_str(), R_OK) != 0){       // The script File only needs read (-r) permissions because the interpreter reads it                  
            _statusCode = 403;// Forbidden: script cannot be read
        }
        else{
            _type = RES_CGI_SCRIPT; //set resource type to CGI
            _cgi.interpreter_path = loc->cgiPath;                   // overwrites save for exec, otherwise empty string
        }                              
    }
    else if (checkextension(_cgi.script_path, ".cgi")){
        if (access(_cgi.script_path.c_str(),R_OK | X_OK) != 0){ // Binary script must have read and execute permissions
            _statusCode = 403;                                  // Forbidden, server understands, but refuses request
        }
        else{
            _type = RES_CGI_SCRIPT;
            _cgi.interpreter_path = "";                             //no interpreter needed                                 //success, script is valid and can be executed
        }
    }
    else
        _type = RES_STATIC_FILE;
    return;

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
        //This is the parent process basically directly after fork()
        sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be started
        //cleanupcgi
        return;
    }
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
    
    //Client::readCgi(); //in real program return without calling read. It will get called automatically when epoll gets triggerd

    return;        
}

static bool add_to_epoll(const int& epoll_fd, const int& fd, uint32_t events) {
    if (epoll_fd < 0 || fd < 0) {
        return false;
    }

    struct epoll_event ev;
    // Zero out the struct to prevent valgrind / uninitialized memory warnings
    std::memset(&ev, 0, sizeof(ev));

    ev.events = events;
    ev.data.fd = fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        std::cerr << "[ERROR] epoll_ctl(EPOLL_CTL_ADD) failed for fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    return true;
}

static bool set_nonblocking(const int& fd) {
    if (fd < 0) {
        return false;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "[ERROR] fcntl(F_GETFL) failed on fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "[ERROR] fcntl(F_SETFL, O_NONBLOCK) failed on fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    return true;
}