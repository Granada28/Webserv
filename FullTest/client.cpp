#include "Client.hpp"
#include "Config.hpp"


static std::string trimTrailingSlashes(std::string s)
{
    while (s.size() > 1 && s[s.size() - 1] == '/')
        s.erase(s.size() - 1);
    return s;
}

static const std::string cleanLocationRoot(const LocationBlock& loc){

    // Only call this function if loc has a root
    // Assume following logic with all paths are normalized and every location has a path.
    // In your configuration syntax (borrowed from Nginx): every location block must have a path
    std::string root = trimTrailingSlashes(loc.root);

    // Check if root ends with loc->path (e.g. "/var/www/cgi-bin" and "/cgi-bin") And erase the location path from the root
    if (loc.path != "/" && 
        root.size() >= loc.path.size() &&
        root.compare(root.size() - loc.path.size(), loc.path.size(), loc.path) == 0)
    {
        root.erase(root.size() - loc.path.size());
    }
    return root;
}

// ════════════════════════════════════════════════════════════════════════
// This function resolves the full disk path of the requested resource based on the location block and server block configuration.
// ════════════════════════════════════════════════════════════════════════
bool Client::get_target_path(const LocationBlock* loc)
{
    std::string root;
    //need to check for root in ServerBlock and LocationBlock. If both are empty, return 500 server misconfiguration error

    if(loc && !loc->root.empty()){
        root = cleanLocationRoot(*loc);
    }
    else if (!_serverBlock->root.empty()){
        root = trimTrailingSlashes(_serverBlock->root);
    }
    else{
        std::cout << "[ERROR] Error get_target_path: No root given for server nor location block" << std::endl;
        _statusCode = 500;
        return false;
    }
    _targetPath = root + parser.request.path;
    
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

    std::string hostname = parser.get_hostname();
    if(hostname.empty()){
        std::cout << "HOST HEADER ERROR" << std::endl;
        return false;
    }

    ServerBlock* matching =  _config.find_server(_server_port, hostname);

    if (matching != NULL){
        std::cout << "[DEBUG] Found matching server block for hostname: " << hostname << std::endl;
        _serverBlock = matching;
    }
    else
        std::cout << "[DEBUG] No matching server block for hostname: " << hostname << ". Using default server block for port: " << _server_port << std::endl;
    
    std::cout << "[DEBUG] Server Max Body Size: " << _serverBlock->client_max_body_size << std::endl;
    
    parser.maxBodySize = _serverBlock->client_max_body_size;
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