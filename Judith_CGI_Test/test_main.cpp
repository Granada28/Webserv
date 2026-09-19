#include "t_test.hpp"


// Helper to determine the matching LocationBlock for the requested URI path
// NGINX behavior:
const LocationBlock* findMatchingLocation(const ServerBlock& server, const std::string& uriPath) {
    const LocationBlock* bestMatch = NULL;
    size_t longestMatch = 0; 

    std::cout << "Inside findMatchingLocation"<< std::endl;
    std::cout << "uriPath: " << uriPath << std::endl;

    for (size_t i = 0; i < server.locations.size(); ++i)
    {
        const std::string& locPath = server.locations[i].path;
        // 1. Check if uriPath starts with locPath
        if (uriPath.find(locPath) == 0 && locPath.length() > longestMatch) {
        // 2. Validate directory boundary
            bool isExact = (uriPath.length() == locPath.length());
            bool locEndsWithSlash = (!locPath.empty() && locPath[locPath.length() - 1] == '/');
            bool nextIsSlash = (uriPath.length() > locPath.length() && uriPath[locPath.length()] == '/');
            bool isRoot = (locPath == "/");

            if (isExact || locEndsWithSlash || nextIsSlash || isRoot) {
                longestMatch = locPath.length();
                bestMatch = &server.locations[i];
            }
        }
    }
    return bestMatch;
}

std::string getroot(const LocationBlock& loc, const ServerBlock& srv){

    //only call this function if either loc or srv has a root!
    //assume following logic with all my paths are normalized and every location has a path.
    //location block might not have a root: take default serverblock
    std::string root = !loc.root.empty() ? loc.root : srv.root;
    // Check if root ends with loc->path (e.g. "/var/www/cgi-bin" and "/cgi-bin") //In your configuration syntax (borrowed from Nginx), every location block must have a path
    if(loc.path != "/" &&
        root.length() >= loc.path.length() &&
        root.compare(root.length() - loc.path.length(), loc.path.length(), loc.path) == 0) //With paths normalized to start with / and end without /, Because your normalizer guarantees loc->path starts with / (i.e. "/bin"), "/var/www/cabin" does not end with "/bin" (cabin $\neq$ /bin).
    {
       root.erase(root.length() - loc.path.length());
    }
    return root;
}

bool checkextension(const std::string& path, const std::string& ext){

    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;       
}


int main(){

    // 1. Manually configure the CGI LocationBlock
    LocationBlock cgiLoc;
    cgiLoc.path = "/cgi-bin";
    cgiLoc.root = "";
    cgiLoc.methods.push_back("GET");
    cgiLoc.methods.push_back("POST");
    cgiLoc.index = "";
    cgiLoc.autoindex = false;
    cgiLoc.cgiPath = "/usr/bin/python3";
    cgiLoc.clientMaxBodySize = 1048576; // 1MB

    // 2. Manually configure the ServerBlock
    ServerBlock srv;
    srv.port = 8080;
    srv.host = "127.0.0.1";
    srv.domains.push_back("localhost");
    srv.root = ".";
    srv.clientMaxBodySize = 10485760; // 10MB
    srv.locations.push_back(cgiLoc);


    //
    HttpRequest req;
    req.method  = "GET";
    req.version = "HTTP/1.1";
    req.uri.path  = "/cgi-bin/calc.py";
    req.uri.query = "input=Hello+World";
    req.uri.raw  = req.uri.path + "?" + req.uri.query;
    req.headers["Host"]            = "localhost:8080";
    req.headers["User-Agent"]      = "Mozilla/5.0";
    req.headers["Accept"]          = "text/plain, text/html, */*";
    req.headers["Connection"]      = "close";
    req.body           = "";
    req.content_length = 0;
    
    // 3. Instantiate the Client (passing dummy fd = -1 and our server block)
    Client cli(-1, srv);    //Client has a default CgiState when created 
    cli.parser.req_ = req;

    //run this inside handleClientRead
    //When the full HTTP request has been received from the browser, launch the CGI and mute EPOLLIN on the client socket so you don't read garbage while waiting for Python
    //....


    // bool test = CgiHandler::isCgiRequest(cli.parser.req_.uri.path); //🚧 
    // std::cout << test<< std::endl;                                   //🚧 
    if (CgiHandler::isCgiRequest(cli.parser.req_.uri.path)) //check uri extension for .py
	{	
		if(CgiHandler::validateCgiFiles(cli) != 200){
            printf("Error from validateCgiFiles()");
            return 0;
        printf("save return from validate cgi function\n");

        CgiHandler::runCGI(cli);
    }
    //
///// ❗ 🚧 In webserv: return here with void to epoll eventloop,
//          If anything went wrong during runCGI(cli), fd and epoll are set to send error response to client via epoll eventloop
//          Only ever read and write if epoll gets triggered in epoll eventloop! 🚧 ❗\\\\\\


//// Write to Child Process
    if (cli.parser.req_.method == "POST" && !cli.parser.req_.body.empty())
        writeCgi(cli);

//// Close write end
    close(cli.cgiState.parent_out); // signal EOF to child, triggers epoll
    cli.cgiState.parent_out = -1;

//// Read from Child Process
    //std::string cgi_output = readcgiState.output(fd_child[0]);
    readCgi(cli);

        //to discuss if the Clients Socket fd should be muted while waiting on CGI to finish

    	return 0;
	}

}



/*
1.
You have your CGI script located in a directory on your machine:
/var/www/my_scripts/
└── echo.py

2.
The Config File Written by an Evaluator
The evaluator wants any URL starting with /cgi-bin/ to run scripts inside /var/www/my_scripts/

location /cgi-bin/ {
    root /var/www/my_scripts;
    cgiPath /usr/bin/python3;
}

3.
A browser or curl requests:
GET /cgi-bin/echo.py HTTP/1.1
    - Configured Location.path: /cgi-bin/
    - Target URI: /cgi-bin/echo.py
    - Configured Location.Root: /var/www/my_scripts

    if root was named alias; you can start a logic that takes away "/cgi-bin/" from /cgi-bin/echo.py



The 3 Options You Have
Option A: Pure Nginx Compliance (No alias)

    Keep strict Nginx root behavior: path = root + uri.

    Catch: You must supply your own test config files during evaluation and explain to your peers: "Our server follows strict RFC and Nginx standards, where root appends the URI. If you want /cgi-bin/test.py, the filesystem must match root/cgi-bin/test.py."

    This is 100% compliant with the subject, but requires you to defend it against confused peers.

Option B: Support both root and alias (Cleanest)

    Keep root doing standard concatenation (root + uri).

    Add a simple alias directive that does replacement (alias + (uri - location)).

    Takes about 10 lines of parsing code, eliminates ambiguity, and gives you bonus credibility for understanding Nginx internals.

    std::string resolvePath(const LocationBlock& loc, const ServerBlock& srv, const std::string& uriPath) {
    // 1. If alias is defined, REPLACE the location prefix
    if (!loc.alias.empty()) {
        std::string relativePath = uriPath.substr(loc.path.length()); 
        return loc.alias + relativePath;
    }

    // 2. Otherwise fall back to root (APPEND the full URI)
    std::string root = !loc.root.empty() ? loc.root : srv.root;
    return root + uriPath;
}

Option C: Make root "Smart" (The Pragmatic 42 Way)
    -Only support root, but detect if the location prefix is already included at the end of the root path:
    // If root already ends with "/cgi-bin", don't append "/cgi-bin" twice
    if (loc.root.length() >= loc.path.length() &&
        loc.root.substr(loc.root.length() - loc.path.length()) == loc.path) {
        return loc.root + uriPath.substr(loc.path.length());
    }
    return loc.root + uriPath;
*/