#ifndef SETUP_HPP
#define SETUP_HPP

#include <iostream>
#include <string>
#include <map>
#include <cctype>
#include <vector>


struct Client;

///// Test

struct LocationBlock {
    std::string path;                   // e.g. "/cgi-bin", "/uploads", "/"
    std::string root;                   // e.g. "/var/www/html"
    std::vector<std::string> methods;   // e.g. ["GET", "POST"]
    std::string index;                  // e.g. "index.html"
    bool autoindex;                     // true / false
    std::string cgiPath;                // e.g. "/usr/bin/python3" (empty if non-CGI)
    std::string redirect;               // return / rewrite directive if applicable
    size_t clientMaxBodySize;

  //LocationBlock() : autoindex(false), clientMaxBodySize(1048576) {}
};

// 2. Represents a single `server { ... }` block == 1 website and its filesstem
struct ServerBlock {
  int             port;                               // e.g. 8080
  size_t  	      max_body_size;
  std::string     host;                   // Listening Socket IP address for bind()
  std::string     root;                   // Default root if location doesn't specify one
  std::vector<std::string> defaultMethods; // Default methods if location doesn't specify any

  std::vector<std::string> domains;       // DomainNames. The NGINX specification allows domains to take any number of space-separated arguments: e.g. ["localhost", "example.com"]. Storing them in a std::vector<std::string> ensures your parser can accept multiple names per line without syntax errors.
  std::map<int, std::string> errorPages;  // 404 -> "/errors/404.html"
  std::vector<LocationBlock> locations; //stores individual location{} blocks of the server{} block

  //ServerBlock() : port(80), host("0.0.0.0"), root("."), max_body_size(10485760) {}
};

// 3. Represents the entire parsed configuration file
class Config {
private:
    std::vector<ServerBlock> _serverBlocks; //stores server{} blocks

public:
    Config() {}
    ~Config() {}

    //void parse(const std::string& configFilePath);
    const std::vector<ServerBlock>& getServers() const {
        return _serverBlocks;
    }

    // 1. Get the first server block for a given port (the first one declared in the config file)
    const ServerBlock* getDefaultServer(int port) const {
        for (size_t i = 0; i < _serverBlocks.size(); ++i) {
            if (_serverBlocks[i].port == port) {
                return &_serverBlocks[i]; // Return first match
            }
        }
        return NULL;
    }

    void addServer(const ServerBlock& server) {
        _serverBlocks.push_back(server);
    }

    ServerBlock* find_server(int port, const std::string& hostname) const; //used when virtual hosting (inside setup.cpp)
    static const LocationBlock* findMatchingLocation(const ServerBlock& server, const std::string& reqPath); //used for routing
};

const Config& setup_test();

#endif