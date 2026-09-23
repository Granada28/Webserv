#include "setup.hpp"

const Config& setup_test(){

    LocationBlock cgiLoc;
    cgiLoc.path = "/cgi-bin";
    cgiLoc.root = "";
    cgiLoc.methods.push_back("GET");
    cgiLoc.methods.push_back("POST");
    cgiLoc.index = "";
    cgiLoc.autoindex = false;
    cgiLoc.cgiPath = "/usr/bin/python3";
    cgiLoc.clientMaxBodySize = 1048576; // 1MB

    // 2. Manually configure ServerBlock
    ServerBlock srv;
    srv.port = 8080;
    srv.host = "0.0.0.0";
    srv.domains.push_back("example.com");
    srv.root = ".";
    srv.max_body_size = 10485760; // 10MB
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
                 server.domains.begin();
             domain != server.domains.end();
             ++domain)
        {
            if (*domain == hostname){
                std::cout << "[DEBUG] Exact domain match found for '" 
                          << hostname << "' on port " << port << std::endl;
                return const_cast<ServerBlock*>(&server);
            }
        }
    }
    std::cout << "[DEBUG] No server block found for port " << port << std::endl;
    return defaultServer;
}