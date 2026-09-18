#include "t_test.hpp"

/*
How to parse the config file.
Config instance should be created ONCE during startup, and stored in Server Class.
When a new client connects via accept(), do not copy the configuration data.
    - Give Client struct a const reference to the Config Setup 
        const Config&       _config;
    - While Parsing HttpRequest, choose the correct server{} block from the _serverBlocks vector inside the _config file
    - Give Client Struct another field to store that reference to the server{} block for easier handeling
        const Server* _ServerBlock

/* 0. Find Server{} Block when parsing HTTP request. 
    Domain AND Port need to match. Compare
    - HTTP Request: Host:"" and Port:""
    - ServerBlock: ServerBlock.domains and ServerBlock.port
    - Search the vector cli.Config.ServerBlocks to match the HTTP request
*/

// 1. Represents a single `location { ... }` block
struct LocationBlock {
    std::string path;                   // e.g. "/cgi-bin", "/uploads", "/"
    std::string root;                   // e.g. "/var/www/html"
    std::vector<std::string> methods;   // e.g. ["GET", "POST"]
    std::string index;                  // e.g. "index.html"
    bool autoindex;                     // true / false
    std::string cgiPath;                // e.g. "/usr/bin/python3" (empty if non-CGI)
    std::string redirect;               // return / rewrite directive if applicable
    size_t clientMaxBodySize;
};

// 2. Represents a single `server { ... }` block == 1 website and its filesstem
struct ServerBlock {
    int port;                               // e.g. 8080
    std::string host;                       // Listening Socket IP address for bind()
    std::vector<std::string> domains;       // DomainNames. The NGINX specification allows domains to take any number of space-separated arguments: e.g. ["localhost", "example.com"]. Storing them in a std::vector<std::string> ensures your parser can accept multiple names per line without syntax errors.
    std::map<int, std::string> errorPages;  // 404 -> "/errors/404.html"
    size_t clientMaxBodySize;
    std::string root;                   // Default root if location doesn't specify one

    std::vector<Location> locations; //stores individual location{} blocks of the server{} block
};

// 3. Represents the entire parsed configuration file
class Config {
private:
    std::vector<Server> _serverBlocks; //stores server{} blocks

public:
    Config();
    ~Config();

    void parse(const std::string& configFilePath);
    const std::vector<ServerBlocks>& getServers() const {
        return _serverBlocks;
    }
};