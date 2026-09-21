#include "../include/Server.cpp"

void Server::serveRequest(Client& cli){

    // still need to check if this request is valid in the sense of Routing
    
    // is upload ?
    // is autoindex?

    //if request is a file:
    // does file exist?
    //Then this code runs:

    if (CgiHandler::isCgiRequest(cli.parser._req.path)) //check uri extension for .py
	{	
		if(CgiHandler::validateCgiFiles(cli) != 200){
            return 0;
        }
        CgiHandler::runCGI(cli);
    }
    else // == static file
        //put static file into req body
        //add header
        //respond by setting clientSocket fd to EPOLLOUT. This will trigger eventloop function handleClientWrite!
}