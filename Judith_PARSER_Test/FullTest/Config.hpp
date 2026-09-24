#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>
#include <vector>
#include <map>
#include <cstddef>
#include <iostream>
#include <cctype>



struct LocationBlock
{
    std::string path;
    std::string root;
    std::vector<std::string> methods;
    std::string index;
    bool autoindex;
    std::string cgiPath;
    std::string uploadPath;
    std::string redirect;
    size_t clientMaxBodySize;
};

struct ServerBlock
{
    int port;
    size_t max_body_size;
    std::string host;
    std::string root;
    std::vector<std::string> defaultMethods;

    std::vector<std::string> domains;
    std::map<int, std::string> errorPages;
    std::vector<LocationBlock> locations;
};

class Config
{
private:
    std::vector<ServerBlock> _serverBlocks;

public:
    Config(){};
    ~Config(){};

    static const Config& setup_test(); //Inside config.cpp JUST for testing, hardcoding a configfile, not for real webserv

    const std::vector<ServerBlock>& getServers() const;

    const ServerBlock* getDefaultServer(int port) const;

    void addServer(const ServerBlock& server) {_serverBlocks.push_back(server);}

    ServerBlock* find_server(
        int port,
        const std::string& hostname
    ) const;

    static const LocationBlock* findMatchingLocation(
        const ServerBlock& server,
        const std::string& reqPath
    );
};



#endif
