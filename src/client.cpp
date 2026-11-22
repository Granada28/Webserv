#include "../include/Client.hpp"
#include "../include/ConfigParser.hpp"

static std::string trimTrailingSlashes(std::string s)
{
    while (s.size() > 1 && s[s.size() - 1] == '/')
        s.erase(s.size() - 1);
    return s;
}


// ════════════════════════════════════════════════════════════════════════
// This function ensures that the root path of a location block does not redundantly include the location's path.
// For example, if a location block has a path of "/cgi-bin" and a root of "/var/www/cgi-bin", this function will return "/var/www" as the clean root.
// ════════════════════════════════════════════════════════════════════════

static const std::string cleanLocationRoot(const LocationBlock& loc, const std::string& uri) {
    std::string root = trimTrailingSlashes(loc.root);
    std::string rel_path;

    // Strip the location prefix from the request URI (alias behavior)
    if (uri.rfind(loc.path, 0) == 0) {
        rel_path = uri.substr(loc.path.length());
    } else {
        rel_path = uri;
    }

    // Ensure leading slash if relative path is not empty
    if (!rel_path.empty() && rel_path[0] != '/') {
        rel_path = "/" + rel_path;
    }

    return root + rel_path;
}

/// no class assigned yet
static bool checkextension(const std::string& path, const std::string& ext){

    std::cout << ext << std::endl;
    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0){
            std::cout << "[DEBUG] Http Request identified as CGI file" << std::endl;
            return true;
        }
    }
    return false;       
}

// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
// Populates cli.CgiProcess.script_path and cli.CgiProcess.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
// called from respond() to check extensions
void Client::static_or_cgi(const LocationBlock* loc){
    
    cgi.script_path = _targetPath; //resolved by get_target_path() and resolve_target() before this function is called
    
    if (checkextension(cgi.script_path, ".py")){
        
        std::cout << "[DEBUG] Http Request identified as CGI file" << std::endl;
        if(loc->cgi_pass.empty()){                               // Interpreter Path MUST be specified in locBLock for .py scripts
            std::cout << "[ERROR] No interpreter path specified in location block for .py script: " << cgi.script_path << std::endl;
            std::cout << " [DEBUG] Fall back to treat .py as static file" << std::endl;
            _type = RES_STATIC_FILE;                                //send 500 Internal Server Error to client because the CGI process could not be started
        }
        else if (access(loc->cgi_pass.c_str(), X_OK) != 0){           // Interpreter File MUST exist and be executable                            
            std::cout << "[ERROR] Interpreter path specified in location block is not executable: " << loc->cgi_pass << std::endl;
            _statusCode = 500;                                  // host fault (Misconfiguration)
        }
        else if (access(cgi.script_path.c_str(), R_OK) != 0){       // The script File only needs read (-r) permissions because the interpreter reads it                  
            std::cout << "[ERROR] CGI script is not readable: " << cgi.script_path << std::endl;
            _statusCode = 403;// Forbidden: script cannot be read
        }
        else{
            _type = RES_CGI_SCRIPT; //set resource type to CGI
            cgi.interpreter_path = loc->cgi_pass;                   // overwrites save for exec, otherwise empty string
        }                              
    }
    else if (checkextension(cgi.script_path, ".cgi")){
        if (access(cgi.script_path.c_str(),R_OK | X_OK) != 0){ // Binary script must have read and execute permissions
            std::cout << "[ERROR] CGI script .cgi is not readable or executable: " << cgi.script_path << std::endl;
            _statusCode = 403;                                  // Forbidden, server understands, but refuses request
        }
        else{
            _type = RES_CGI_SCRIPT;
            cgi.interpreter_path = "";                             //no interpreter needed                                 //success, script is valid and can be executed
        }
    }
    else
        _type = RES_STATIC_FILE;
    return;

}

// ════════════════════════════════════════════════════════════════════════
// This function resolves the full disk path of the requested resource based on the location block and server block configuration.
// ════════════════════════════════════════════════════════════════════════
bool Client::get_target_path(const LocationBlock* loc)
{

    const std::string& uri = parser.request.path;

    if (loc && !loc->root.empty())            // alias: replace the location prefix
        _targetPath = cleanLocationRoot(*loc, uri);
    else if (!_serverBlock->root.empty())
        _targetPath = trimTrailingSlashes(_serverBlock->root) + uri;
    else
    {
        _statusCode = 500;                     // no root anywhere: misconfiguration
        std::cout << "[ERROR] Error get_target_path: No root given for server nor location block" << std::endl;
        return false;
    }
    return true;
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
    if (allowed_methods == NULL || allowed_methods->empty()) {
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


// ════════════════════════════════════════════════════════════════════════
// This function checks if the Host header in the HTTP request matches any server block for the given port.
// If no match is foind, it defaults to the first server block for that port.
// ════════════════════════════════════════════════════════════════════════
bool Client::virtual_hosting(){

    std::string hostname = parser.validHostname();
    if(hostname.empty()){
        std::cout << "HOST HEADER EMPTY" << std::endl;
        return false;
    }

    const ServerBlock* matching =  _config.matchServer(hostname, _server_port);

    if (matching == NULL){ // Port is not definded in any Server Block
        
        return false;
    }

    if (matching != NULL){
        std::cout << "[DEBUG] Found matching server block for hostname: " << hostname << std::endl;
        _serverBlock = matching;
    }
    else
        std::cout << "[DEBUG] No matching server block for hostname: " << hostname << ". Using default server block for port: " << _server_port << std::endl;
  
    parser.setMaxBodySize(_serverBlock->client_max_body_size); //overwrite default
    return true;
}

static timespec timestamp()
{
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts;
}

Client::Client(int fd, const int& epoll_fd, int port, const ConfigParser& ConfigFile)
        : 
        _bytes_sent(0),
        _bytes_to_send(0),
        _client_fd(fd),
        epoll_fd(epoll_fd),
        keep_alive(true),
        discard_request_body(false),
        _last_activity(timestamp()),
        _server_port(port),
        _serverBlock(NULL),			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
        _config(ConfigFile)
    {
        _statusCode = 200;
        _type = RES_ERROR;
        const std::vector<ServerBlock>& servers = ConfigFile.getServers();
        for (size_t i = 0; i < servers.size(); ++i) {
            if (servers[i].port == port) {          // default server for this port until Host header is parsed
                _serverBlock = &servers[i];
                break;
            }
        }
        if (_serverBlock == NULL && !servers.empty())
            _serverBlock = &servers[0];
    }
