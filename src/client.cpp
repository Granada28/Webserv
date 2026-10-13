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
    std::cout << "[DEBUG] Resolved target path: " << _targetPath << std::endl;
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

    std::string hostname = parser.get_hostname();
    if(hostname.empty()){
        std::cout << "HOST HEADER ERROR" << std::endl;
        return false;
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

Client::Client(int fd, const int& epoll_fd, int port, const ConfigParser& ConfigFile)
        : 
        _bytes_sent(0),
        _bytes_to_send(0),
        _client_fd(fd),
        epoll_fd(epoll_fd),
        keep_alive(true),
        _last_activity(timestamp()),
        _server_port(port),
        _serverBlock(NULL),			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
        _config(ConfigFile)
    {
        out_buffer[0] = '\0';
    }

CgiProcess::CgiProcess() 
    : pid(-1),
      cgi_stdin(-1),
      cgi_stdout(-1),
      state(CGI_NOT_STARTED),
      eof_reached(false),
      child_exited(false), 
      exit_status(0),
      total_bytes_written(0),
      total_bytes_read(0), 
      start_time(0),
      script_path(""),
      interpreter_path("")
      {}