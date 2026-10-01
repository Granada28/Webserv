#include "Client.hpp"
#include "Config.hpp"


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
    std::cout << "[DEBUG] Error get_target_path: No root given for server nor location block" << std::endl;
    _statusCode = 500;
    return false; //500s erver misonfiguration: Server OR location need a root!
}




bool Client::is_method_allowed(const LocationBlock* loc, const std::string& method)
{
    const std::vector<std::string>* allowed_methods = NULL;
    bool allowed = false;

    // 1. If location exists and defines its own methods, use them
    if (loc != NULL && !loc->allowed_methods.empty()) {
        allowed_methods = &loc->allowed_methods;
    }
    // 2. Otherwise check serverblock for default methods
    else if (!_serverBlock->defaultMethods.empty()) { //check not necesary: cli.serverBlock != nullptr && 
        std::cout << "[DEBUG] Using server methods from server block" << std::endl;
        allowed_methods = &this->_serverBlock->defaultMethods;
    }
    // 3. Still no allowed methods found
    if (allowed_methods == NULL) {
        std::cout << "[DEBUG] Defaulting to allow GET." << std::endl;
        allowed = (method == "GET"); // Default to allowing GET if no methods are specified
    }
    else{
        std::cout << "[DEBUG] Look for method " << method << " in allowed methods." << std::endl;
        allowed = (std::find(allowed_methods->begin(), allowed_methods->end(),
                    method) != allowed_methods->end());
    }

    if (!allowed) {
        _statusCode = 405; // Method Not Allowed
    }
    return allowed;
}

bool Client::virtual_hosting(){

    std::string hostname = _parser.get_hostname();
    if(hostname.empty()){
    std::cout << "HOST HEADER ERROR" << std::endl;
    return false;
    // parsing abbrechen, need to set parser state,
    }

    ServerBlock* matching =  _config.find_server(_server_port, hostname);

    if (matching != NULL){
        std::cout << "[DEBUG] Found matching server block for hostname: " << hostname << std::endl;
        _serverBlock = matching;
    }
    else
        std::cout << "[DEBUG] No matching server block for hostname: " << hostname << ". Using default server block for port: " << _server_port << std::endl;
    
    std::cout << "[DEBUG] Server Max Body Size: " << _serverBlock->client_max_body_size << std::endl;
    
    _parser.maxBodySize = _serverBlock->client_max_body_size;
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