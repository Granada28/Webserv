#include "test.hpp"


//what happens if i register a fd with epoll but my epoll eventloop cannot identify the fds because of what i check in that loop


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
    req.path  = "/cgi-bin/calc.py";
    req.query = "input=Hello+World";
    req.uri.raw  = req.path + "?" + req.query;
    req.headers["Host"]            = "localhost:8080";
    req.headers["User-Agent"]      = "Mozilla/5.0";
    req.headers["Accept"]          = "text/plain, text/html, */*";
    req.headers["Connection"]      = "close";
    req.body           = "";
    req.content_length = 0;
    
    // 3. Instantiate the Client (passing dummy fd = -1 and our server block)
    Client cli(-1, srv);    //Client has a default CgiState when created 
    cli.parser._req = req;

    //run this inside handleClientRead()
    //When the full HTTP request has been received from the browser, launch the CGI and mute EPOLLIN on the client socket so you don't read garbage while waiting for Python
    //....

    //maybe do 1,2,3,4 while parsing the HTTP Reuqest!

	// 1. Routing. Check Uri path against servers{} location blocks in config file
		locationBlock = findLocationBlock(ServerBlock, ) 
	// 2. Check if request method is allowed in the block
	// 3. Create actual Filepath using root + URI path
		std::string fullPath = root(from config file) + cli.parser._req.path; //full path to file on disk
	/* 4. Check if the Filepath matches an existing file
		- check for file or directory
		-> if its a directory: exit and handle directory!*\
	
	// ---- At this point its true: The requested File exists!



    // bool test = CgiHandler::isCgiRequest(cli.parser._req.path); //🚧 
    // std::cout << test<< std::endl;                                   //🚧 
    if (CgiHandler::isCgiRequest(cli.parser._req.path)) //check uri extension for .py
	{	
		if(CgiHandler::validateCgiFiles(cli) != 200){
            printf("Error from validateCgiFiles()");
            return 0;
        }
        printf("save return from validate cgi function, now calling runCGI()\n");
        CgiHandler::runCGI(cli);
    }
   //return 0;
    //
///// ❗ 🚧 In webserv: handleClientRead() returns here with void to epoll eventloop.
//          Pipes are registered with epoll. 
//                - Write end is registeres with EPOLLOUT, this will trigger epollevent if there is free buffer space. So Writing to child will start immidiatly most of the time and contnue unitil buffer is full, then wait until its free again (Existential is, that read end in child remains open)
//          If anything went wrong during runCGI(cli), fd and epoll are set to send error response to client via epoll eventloop
//          Only ever read and write if epoll gets triggered in epoll eventloop! 🚧 ❗\\\\\\

/*
//// Write to Child Process
    if (cli.parser._req.method == "POST" && !cli.parser._req.body.empty())
        CgiHandler::writeCgi(cli);

*/
//// Close write end
    close(cli.cgiState.parent_out); // signal EOF to child, triggers epoll
    cli.cgiState.parent_out = -1;

//// Read from Child Process
    CgiHandler::readCgi(cli);

        //to discuss if the Clients Socket fd should be muted while waiting on CGI to finish

    return 0;
}


