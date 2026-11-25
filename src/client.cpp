#include "Client.hpp"
#include "ConfigParser.hpp"
#include "Server.hpp"

static std::string trimTrailingSlashes(std::string s)
{
    while (s.size() > 1 && s[s.size() - 1] == '/')
        s.erase(s.size() - 1);
    return s;
}

// ════════════════════════════════════════════════════════════════════════
// This function ensures that the root path of a location block does not
// redundantly include the location's path. For example, if a location block has
// a path of "/cgi-bin" and a root of "/var/www/cgi-bin", this function will
// return "/var/www" as the clean root.
// ════════════════════════════════════════════════════════════════════════
static const std::string cleanLocationRoot(const LocationBlock& loc, const std::string& uri)
{
    std::string root = trimTrailingSlashes(loc.root);
    std::string rel_path;

    if (uri.rfind(loc.path, 0) == 0)
        rel_path = uri.substr(loc.path.length());
    else
        rel_path = uri;

    if (!rel_path.empty() && rel_path[0] != '/')
        rel_path = "/" + rel_path;

    return root + rel_path;
}

bool Client::checkextension(const std::string& path, const std::string& ext)
{
    if (ext.empty() || path.length() < ext.length())
        return false;

    if (path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
    {
        // std::cout << "[DEBUG] Http Request identified as CGI file (" << ext <<
        // ")" << std::endl;
        return true;
    }
    return false;
}

// Checks if interpreter is needed, interpreter exists with -x permission, and
// script has readable/executable permissions. Populates cli.cgi.script_path and
// cli.cgi.interpreter_path, and sets _statusCode (200 on success, or
// 403/404/500).
bool Client::check_cgi(const LocationBlock *loc) {
  cgi.script_path = _targetPath;

  if (loc == NULL || loc->cgi_ext.empty()) //no cgi extension defined for this location
    return false;
  
  //42 tester .bla and GET is not cgi, other cgi extensions can be with GET
  if (loc->cgi_ext == ".bla" && parser.request.method != "POST")
    return false;

  //check .cgi first, because it doesnt need an interpreter
  if (loc->cgi_ext == ".cgi" && checkextension(cgi.script_path, ".cgi")) {
    struct stat st;
    if (stat(cgi.script_path.c_str(), &st) != 0) {
      _statusCode = (errno == EACCES) ? 403 : 404;
      _type = RES_ERROR;
      return true;
    }
    if (!S_ISREG(st.st_mode) ||
        access(cgi.script_path.c_str(), R_OK | X_OK) != 0) {
      _statusCode = 403;
      _type = RES_ERROR;
      return true;
    }
    _statusCode = 200;
    _type = RES_CGI_SCRIPT;
    cgi.interpreter_path = "";
    return true;
  }

  if (checkextension(cgi.script_path, loc->cgi_ext)) 
  {
    //cgi extension matches but no interpreter defined for this location, abort
    if (loc->cgi_pass.empty() || access(loc->cgi_pass.c_str(), X_OK) != 0){
      _statusCode = 500;
      _type = RES_ERROR;
      return true;
    }

    //do not check if script exists in case of .bla
    if (loc->cgi_ext != ".bla") {
      struct stat st;
      if (stat(cgi.script_path.c_str(), &st) != 0) {
        _statusCode = (errno == EACCES) ? 403 : 404;
        _type = RES_ERROR;
        return true;
      }
      if (!S_ISREG(st.st_mode) || access(cgi.script_path.c_str(), R_OK) != 0) {
        _statusCode = 403;
        _type = RES_ERROR;
        return true;
      }
    }

    _statusCode = 200;
    _type = RES_CGI_SCRIPT;
    cgi.interpreter_path = loc->cgi_pass;
    return true;
  }


  return false;
}

// ════════════════════════════════════════════════════════════════════════
// This function resolves the full disk path of the requested resource based on
// the location block and server block configuration.
// ════════════════════════════════════════════════════════════════════════
bool Client::get_target_path(const LocationBlock* loc)
{
    const std::string& uri = parser.request.path;

    if (loc && !loc->root.empty())
        _targetPath = cleanLocationRoot(*loc, uri);
    else if (!_serverBlock->root.empty())
        _targetPath = trimTrailingSlashes(_serverBlock->root) + uri;
    else
    {
        _statusCode = 500;
        std::cout << "[ERROR] Error get_target_path: No root given for server nor "
                     "location block"
                  << std::endl;
        return false;
    }
    return true;
}

bool Client::is_method_allowed(const LocationBlock* loc, const std::string& method)
{
    const std::vector<std::string>* allowed_methods = NULL;
    bool                            allowed = false;

    if (loc != NULL && !loc->allowed_methods.empty())
    {
        allowed_methods = &loc->allowed_methods;
    }
    else if (!_serverBlock->defaultMethods.empty())
    {
        // std::cout << "[DEBUG] Using server methods from server block" <<
        // std::endl;
        allowed_methods = &this->_serverBlock->defaultMethods;
    }

    if (allowed_methods == NULL || allowed_methods->empty())
    {
        // std::cout << "[DEBUG] Defaulting to allow GET." << std::endl;
        allowed = (method == "GET");
    }
    else
    {
        // std::cout << "[DEBUG] Look for method " << method << " in allowed
        // methods." << std::endl;
        allowed = (std::find(allowed_methods->begin(), allowed_methods->end(), method) !=
                   allowed_methods->end());
    }

    if (!allowed)
        _statusCode = 405;
    return allowed;
}

// ════════════════════════════════════════════════════════════════════════
// This function checks if the Host header in the HTTP request matches any
// server block for the given port. If no match is found, it defaults to the
// first server block for that port.
// ════════════════════════════════════════════════════════════════════════
bool Client::virtual_hosting()
{
    // Host is mandatory in HTTP/1.1; HTTP/1.0 clients fall back to the
    // default server block for the port.
    std::string hostname = parser.validHostname();
    if (hostname.empty() && parser.request.version != "HTTP/1.0")
        return false;

    const ServerBlock* matching = _config.matchServer(hostname, _server_port);
    if (matching == NULL)
    {
        // std::cout << "[DEBUG VIRTUAL HOSTING] No Port bound to this IP. Port: "
        // << _server_port << std::endl;
        return false;
    }

    _serverBlock = matching;

    const LocationBlock* loc = ConfigParser::findLocation(*matching, parser.request.path);
    if (loc != NULL && loc->has_max_body_size == true)
        parser.setMaxBodySize(loc->client_max_body_size);
    else
        parser.setMaxBodySize(_serverBlock->client_max_body_size);

    return true;
}

Client::Client(int fd, const int& epoll_fd, int port, const ConfigParser& ConfigFile)
    : _bytes_sent(0),
      _bytes_to_send(0),
      _client_fd(fd),
      epoll_fd(epoll_fd),
      keep_alive(true),
      _last_activity(timestamp()),
      _server_port(port),
      _serverBlock(NULL),
      _config(ConfigFile)
{
    _statusCode = 200;
    _type = RES_ERROR;
    const std::vector<ServerBlock>& servers = ConfigFile.getServers();
    for (size_t i = 0; i < servers.size(); ++i)
    {
        if (servers[i].port == port)
        {
            _serverBlock = &servers[i];
            break;
        }
    }
    if (_serverBlock == NULL && !servers.empty())
        _serverBlock = &servers[0];
}

Client::~Client() {}


ResourceType Client::getResourceType() const {
   return _type; 
  }

std::string Client::targetPath() const {
   return _targetPath; 
  }

int Client::statusCode() const {
   return _statusCode; 
  }

const ServerBlock&  Client::getServerBlock() const {
   return *_serverBlock; 
  }

HttpParser& Client::getParser() {
   return parser; 
  }

const HttpParser& Client::getParser() const {
   return parser; 
  }

int Client::getServerPort() const { 
  return _server_port; 
}
