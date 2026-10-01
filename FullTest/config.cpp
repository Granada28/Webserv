#include "Config.hpp"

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

    // 2. Manually configure ServerBlock
    ServerBlock srv;
    srv.port = 8080;
    srv.host = "0.0.0.0";
    srv.server_names.push_back("example.com");
    srv.root = ".";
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

const LocationBlock* Config::findLocation(const ServerBlock& srv,
                                                 const std::string& uri_path) const
{
    const LocationBlock* best    = NULL;
    size_t               bestLen = 0;

    for (size_t i = 0; i < srv.locations.size(); ++i)
    {
        const LocationBlock& loc = srv.locations[i];
        const std::string&   p   = loc.path;

        if(p.empty() || p.size() < bestLen)
        
        // Does uri_path start with p? (compare more efficient than substr)
        if (uri_path.compare(0, p.size(), p) != 0)
            continue;

        // if (uri_path.size() < p.size())  // Already handled by the check above // Comment out if we want real ngnix behaviour because loc=/img does match uri=/images/cat.png in nginx,
        //      continue;
        // if (uri_path.substr(0, p.size()) != p) //substr would allocate a temp std::string
        //     continue;
        // if (p.size() < uri_path.size() && uri_path[p.size()] != '/') // Non Ngnix behaviour. Makes uri=/folder/file.txt with p=/fol a non match. Need to think about that
        //     continue;

        if (p.size() >= bestLen)
        {
            bestLen = p.size();     // EG uri="imgColor/cat.png": p="/img" will match but p="/imgColor" will win
            best    = &loc;
        }
    }
    return best;
}
