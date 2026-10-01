#include "../include/Config.hpp"
#include "../include/tempMono.hpp"

const Config& Config::setup_test(){

    LocationBlock cgiLoc;
    cgiLoc.path = "/cgi-bin";
    cgiLoc.root = "./cgi-bin";
    cgiLoc.allowed_methods.push_back("GET");
    cgiLoc.allowed_methods.push_back("POST");
    cgiLoc.index = "";
    cgiLoc.autoindex = false;
    cgiLoc.cgiPath = "/usr/bin/python3";
    cgiLoc.client_max_body_size = 1048576; // 1MB

    // LocationBlock new;
    // cgiLoc.path = "/cgi-bin";
    // cgiLoc.root = "./cgi-bin";
    // cgiLoc.allowed_methods.push_back("GET");
    // cgiLoc.allowed_methods.push_back("POST");
    // cgiLoc.index = "";
    // cgiLoc.autoindex = false;
    // cgiLoc.cgiPath = "/usr/bin/python3";
    // cgiLoc.client_max_body_size = 1048576; // 1MB

    // 2. Manually configure ServerBlock
    ServerBlock srv;
    srv.port = TEST_PORT;
    srv.host = TEST_ADDR;
    srv.server_names.push_back("example.com");
    srv.root = "./config/test_htmls";
    srv.client_max_body_size = 10485760; // 10MB
    srv.locations.push_back(cgiLoc);

    // 3. Register server block into Config
    Config* config = new Config;
    config->addServer(srv);

    return *config;
}

ServerBlock* Config::find_server(int port, const std::string& hostname) const
{
    ServerBlock* defaultServer = NULL;

    for (std::vector<ServerBlock>::const_iterator it =
             _serverBlocks.begin();
         it != _serverBlocks.end();
         ++it)
    {
        const ServerBlock& server = *it;

        if (server.port != port)
            continue;

        if (defaultServer == NULL)
            defaultServer = const_cast<ServerBlock*>(&server);

        for (std::vector<std::string>::const_iterator domain =
                 server.server_names.begin();
             domain != server.server_names.end();
             ++domain)
        {
            if (*domain == hostname){
                // std::cout << "[DEBUG] Exact domain match found for '"  << hostname << "' on port " << port << std::endl;
                return const_cast<ServerBlock*>(&server);
            }
        }
    }
    // std::cout << "[DEBUG] No server block found for port " << port << std::endl;
    return defaultServer;
}

//will return NULL if no matchingBlock was found
const LocationBlock* Config::findMatchingLocation(const ServerBlock& server, const std::string& path) {
    const LocationBlock* bestMatch = NULL;
    size_t longestMatch = 0; 

    for (size_t i = 0; i < server.locations.size(); ++i)
    {
        const std::string& locPath = server.locations[i].path;
        // 1. Check if uriPath starts with locPath
        if (path.find(locPath) == 0 && locPath.length() > longestMatch) {
        // 2. Validate directory boundary
            bool isExact = (path.length() == locPath.length());
            bool locEndsWithSlash = (!locPath.empty() && locPath[locPath.length() - 1] == '/');
            bool nextIsSlash = (path.length() > locPath.length() && path[locPath.length()] == '/');
            bool isRoot = (locPath == "/");

            if (isExact || locEndsWithSlash || nextIsSlash || isRoot) {
                longestMatch = locPath.length();
                bestMatch = &server.locations[i];
                // std::cout << "[DEBUG] Found matching location: " << locPath << std::endl;
            }
        }
    }
    // std::cout << "[DEBUG]  No matching location found." << std::endl;
    return bestMatch;
}