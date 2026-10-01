#include "../include/ConfigParser.hpp"
#include "../include/tempMono.hpp"

const ConfigParser& ConfigParser::setup_test(){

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
    ConfigParser* config = new ConfigParser;

    config->_servers.push_back(srv);

    return *config;
}



