#include "Client.hpp"
#include "Config.hpp"

static bool checkextension(const std::string& path, const std::string& ext);

void Client::readCgi()
{
    char buffer[4096]; // Read in chunks of 4 KB
    ssize_t bytes_read;

    // std::cout << "[DEBUG] Reading from CGI child process (fd: " << _cgi.parent_in << ")..." << std::endl;
    int fd = _cgi.parent_in;
    //int flags = fcntl(fd, F_GETFL);

    while ((bytes_read = read(_cgi.parent_in, buffer, sizeof(buffer))) > 0) {// Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
        // std::cout << "[DEBUG] read() fetched " << bytes_read << " bytes:" << std::endl;
        _cgi.raw_output.append(buffer, static_cast<size_t>(bytes_read));
    }
    
    close(_cgi.parent_in); // Close the read end of the pipe after reading all output from the child proces
      _cgi.parent_in = -1;

    // --- POST-READ DIAGNOSTIC ---

    if (bytes_read == 0)
    {
      std::cerr << "Result: EOF reached cleanly (Pipe write-end closed by child).\n" << std::endl;
      int exit_status = 0;
      waitpid(_cgi.pid, &exit_status, WNOHANG);
      _cgi.is_active = false;
      
      // // --- C. Parse output into HTTP response ---
      if (WIFEXITED(exit_status) && WEXITSTATUS(exit_status) != 0)
      {// Script crashed or exited with error
          std::cout << "Error: CGI script exited with non-zero status: " << WEXITSTATUS(exit_status) << std::endl;
          //send Error Response;
      }       
        else
        {// Build proper HTTP/1.1 200 OK + CGI headers + CGI body
          // std::cout << "[DEBUG] CGI script exited successfully with status: " << WEXITSTATUS(exit_status) << std::endl;
          if(CgiHandler::isValidCgiOutput(_cgi.raw_output, _cgi.cgi_response, *this))
          {
            std::cout << "===========CGI OUTPUT=================\n";
            std::cout << "CGI Output parsed successfully." << std::endl;
            std::cout << "CGI Status Code: " << _cgi.cgi_response.cgi_statusCode << std::endl;
            std::cout << "CGI Status Message: " << _cgi.cgi_response.cgi_statusMessage << std::endl;
            std::cout << "CGI Headers:" << std::endl;
            for (std::map<std::string, std::string>::const_iterator it = _cgi.cgi_response.cgi_headers.begin(); it != _cgi.cgi_response.cgi_headers.end(); ++it)
            {
                std::cout << "  " << it->first << ": " << it->second << std::endl;
            }
            std::cout << "CGI Body: " << _cgi.cgi_response.cgi_body << std::endl;     
            //send HTTP Response to client
          }
          else
          {
            std::cout << "Error: Failed to parse CGI output." << std::endl;
            //send Error Response;
          }
        }
    } 
    else if (bytes_read < 0) {
      int saved_errno = errno;
      std::cerr << "Result: read() ERROR!" << std::endl;
      std::cerr << "  -> raw errno: " << saved_errno << std::endl;
      std::cerr << "  -> strerror:  " << strerror(saved_errno) << std::endl;

      switch (saved_errno) {
        case EBADF:
          std::cerr << "  -> DIAGNOSIS: EBADF (Bad file descriptor). The fd " << fd 
                    << " is either closed, negative, or never opened properly.\n";
          break;
        case EAGAIN: // or EWOULDBLOCK
          std::cerr << "  -> DIAGNOSIS: EAGAIN / EWOULDBLOCK. The FD is non-blocking "
                    << "and there are zero bytes available in the pipe buffer.\n";
          break;
        case EINTR:
          std::cerr << "  -> DIAGNOSIS: EINTR. The read() call was interrupted by a signal.\n";
          break;
        case EIO:
          std::cerr << "  -> DIAGNOSIS: EIO. Low-level I/O hardware or driver failure.\n";
          break;
        case EISDIR:
          std::cerr << "  -> DIAGNOSIS: EISDIR. The FD refers to a directory, not a pipe.\n";
          break;
        default:
          std::cerr << "  -> DIAGNOSIS: Unexpected errno encountered.\n";
          break;
        }
    }
}

void Client::writeCgi(){
    // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
    // HTTP Request Headers have been passed to Child via envMap

    _cgi.bytes_written = 0;
    const char* buf = _parser._req.body.data();
    size_t bytes_left = _parser._req.body.size();
    size_t total_written = 0;

    while (bytes_left > 0) {
        ssize_t written = write(_cgi.parent_out, buf + total_written, bytes_left);
        if (written <= 0) {
            //close all pipes, delete their epoll
            //register client fd for EPOLLOUT
            //write HTTP Response to CLIENT FD =  trigger handleClientWrite()
        }
        total_written += written;
        bytes_left -= written;
    }
    if(bytes_left == 0){
        //close parent_out pipe, delete their epoll
        //closing pipe meand Child has complete input and can now run.
        //function needs to return safely
    }
}


void Client::runCgi()
{ 
    //Setup pipes, fork(), and execve()
    int exitcode = CgiHandler::execCgi(_cgi, *this);
    //This is the parent process basically directly after fork()
    if (exitcode != 0) {
        std::cerr << "CGI exec failed" << std::endl;
        return;
    }
    //CgiHandler::epollSetupCGI(*this); // 🚧   activate later in real program 🚧 
    if(_parser._req.method == "POST" && !_parser._req.body.empty()){
      // std::cout << "[DEBUG] Writing HTTP Request body to CGI child process (fd: " << std::endl;
      Client::writeCgi();
    }

    //Always close parent_out so child receives EOF on stdin!
    if (_cgi.parent_out != -1) {
        close(_cgi.parent_out);
        _cgi.parent_out = -1;
    }

    Client::readCgi();
    // std::cout << "[DEBUG] CGI child process started with PID: " << _cgi.pid << std::endl;
    
    //in real webserv, return here
    //the parent process will not waitpid() here, but will continue to epollwait() for events on the child process pipe. When the child process writes to the pipe, epollwait() will trigger and readCgi() will be called to read the output from the child process.

    // std::cout << "[DEBUG] Finished writing to CGI child process (fd: " << _cgi.parent_out << ")." << std::endl;
    return;        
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
// Populates cli.cgiState.script_path and cli.cgiState.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
// called from respond() to check extensions
int Client::checkCgiRequest(const LocationBlock* loc){
    
    _cgi.script_path = _targetPath; //resolved by get_target_path() and resolve_target() before this function is called
    
    const std::string ext = ".py";
    if (checkextension(_cgi.script_path, ".py")){
        //std::cout << "inside .py check file" << std::endl;
        if(loc->cgiPath.empty())                        // Interpreter Path MUST be specified in locBLock for .py scripts
            return 500;                                 // Misconfiguration
        if (access(loc->cgiPath.c_str(), X_OK) != 0)    // Interpreter File MUST exist and be executable
            return 500;                                 //host fault (Misconfiguration)
        if (access(_cgi.script_path.c_str(), R_OK) != 0)    // The script File only needs read (-r) permissions because the interpreter reads it
            return 403;                                 // Forbidden: script cannot be read
        _cgi.interpreter_path = loc->cgiPath;       // overwrites save for exec, otherwise empty string
    }
    else if (checkextension(_cgi.script_path, ".cgi")){
        if (access(_cgi.script_path.c_str(),R_OK | X_OK) != 0) //Binary script must have read and execute permissions
            return 403;                                            // Forbidden, server understands, but refuses request
        _cgi.interpreter_path = "";                        //no interpreter needed
    }
    else
        return 0; //not a cgi request, no .py or .cgi extension

    return 200;
}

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



bool Client::get_target_path(const LocationBlock* loc)
{
    //need to check for root in ServerBlock and LocationBlock. If both are empty, return 500 server misconfiguration error

    if(loc && !loc->root.empty()){
        const std::string cleanRoot = get_cleanLocationRoot(*loc); //can take server root if loc has no root
        this->_targetPath = cleanRoot + _parser._req.path;
        // std::cout << "[DEBUG] Found location root: " << cleanRoot << std::endl;
        return true;
    }
    if(!this->_serverBlock->root.empty()){
        //No loc root, but server root exists
        this->_targetPath = this->_serverBlock->root + this->_parser._req.path;
        // std::cout << "[DEBUG] Found Server root: " << this->_serverBlock->root << std::endl;
        return true;
    }
    // std::cout << "[DEBUG] Error get_target_path: No root given for server nor location block" << std::endl;
    return false; //500s erver misonfiguration: Server OR location need a root!
}




bool Client::is_method_allowed(const LocationBlock* loc)
{
    // No matching location -> use server/default behavior.
    // Adjust this depending on how your default location is represented.
    // std::cout << "[DEBUG] Inside is_method_allowed" << std::endl;
    // std::cout << "[DEBUG] Location pointer is " << loc << std::endl;

    const std::vector<std::string>* allowed_methods = nullptr;

    // 1. If location exists and defines its own methods, use them
    if (loc != nullptr && !loc->allowed_methods.empty()) {
        allowed_methods = &loc->allowed_methods;
    }
    // 2. Otherwise check serverblock for default methods
    else if (!_serverBlock->defaultMethods.empty()) { //check not necesary: cli.serverBlock != nullptr && 
        // std::cout << "[DEBUG] Using server methods from server block" << std::endl;
        allowed_methods = &this->_serverBlock->defaultMethods;
    }
    // 3. Still no allowed methods found
    if (allowed_methods == nullptr) {
        // std::cout << "[DEBUG] No allowed methods found in location or server block. Defaulting to allow GET." << std::endl;
        // std::cout << "[DEBUG] Compare is request method == \"GET\". Bool: " << (this->_parser._req.method == "GET") << std::endl;
        return this->_parser._req.method == "GET"; // Default to allowing GET if no methods are specified
    }

    // Check if the requested method exists in the resolved allowed list
    std::vector<std::string>::const_iterator it = std::find(
        allowed_methods->begin(),
        allowed_methods->end(),
        this->_parser._req.method
    ); 
    // std::cout << "[DEBUG] Method " << this->_parser._req.method << " is " << (it != allowed_methods->end() ? "allowed" : "not allowed") << std::endl;
    return it != allowed_methods->end(); //true if method is allowed, false otherwise
}

bool Client::virtual_hosting(){

  std::string hostname = _parser.get_hostname();
  if(hostname.empty()){
    std::cout << "HOST HEADER ERROR" << std::endl;
    return false;
    // parsing abbrechen, need to set parser state,
  }

  ServerBlock* selected =
    _config.find_server(_server_port, hostname);

  if (selected != NULL)
    _serverBlock = selected;
    return true;
}



Client::Client(int fd, int port, const Config& ConfigFile)
        : 
        keep_alive(true),
        _client_fd(fd),
          _server_port(port),
          _serverBlock(NULL),			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
          _config(ConfigFile)
    {
        buffer[0] = '\0';
    }