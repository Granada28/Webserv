#include "valid.hpp"
#include "Client_t.hpp"
//#include "cgi_t.hpp"

void serve_request(Client& cli);

// ------------------------------------------------------------
// Print parsed result
// ------------------------------------------------------------

void HttpParser::print_result()
{   
    std::cout << "\n========== RESULT " << _n << "==========\n";

    if (_state == PS_ERROR){
        std::cout << "State: ERROR\n";
        std::cout << "============================\n";
        return;
    }
    if (_state == PS_HEADERS)
        std::cout << "State: PS_HEADERS\n";
    else if (_state == PS_COMPLETE)
        std::cout << "State: COMPLETE\n";
    else if (_state == PS_BODY_CONTENT_LENGTH)
        std::cout << "State: BODY_CONTENT_LENGTH\n";
    else if (_state == PS_BODY_CHUNKED)
        std::cout << "State: BODY_CHUNKED\n";

    std::cout << "\nRequest Line:\n";
    std::cout << "Method: " << _req.method << std::endl;
    std::cout << "Version: " << _req.version << std::endl;
    std::cout << "Path: " << _req.path << std::endl;
    std::cout << "Query: " << _req.query << std::endl;


    std::cout << "\nHeaders:\n";

    for (std::map<std::string, std::string>::iterator it =
             _req.headers.begin();
         it != _req.headers.end();
         ++it)
    {
        std::cout << "[" << it->first << "] = ["
                  << it->second << "]\n";
    }

    std::cout << "Content-Length: "
              << _req.content_length << "\n";

    std::cout << "Body: "
            << _req.body << "\n";

    std::cout << "============================\n";
}

int main()
{    
    //Test server request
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

        // 2. Manually configure one ServerBlock
        ServerBlock srv;
        srv.port = 8080;
        srv.host = "127.0.0.1";
        srv.domains.push_back("localhost");
        srv.root = ".";
        srv.max_body_size = 10485760; // 10MB
        srv.locations.push_back(cgiLoc);

    std::cout << "\n========== Valid Request ==========\n";

    std::string request =
        "GET /index.html?ThisIsAQuery HTTP/1.1\r\n"
        "Host: example.com\r\n"
        "User-Agent: test-client\r\n"
        "Accept: text/html\r\n"
        "Content-Length: 5\r\n"
        "\r\n\r\n"
        "Hello"
        "POST /index.html?ThisIsAQuery HTTP/1.1\r\n"
        "Host: example.com\r\n"
        "User-Agent: test-client2\r\n"
        "Accept: text2/html\r\n"
        "Content-Length: 15\r\n"
        "\r\n\r\n"
        "HelloHelloHello";

    Client cli(-1, 8080);
    cli.serverBlock = &srv;
    HttpParser& parser = cli.parser;
    //HttpParser parser(1);

    std::cout << "===========First Parsing START=================\n" << std::endl;
    //Parse first get request
    parser.feed(request.data(), request.size());
    parser.process();
    if (parser.get_state() == PS_HEADERS_COMPLETE){
        //virtual_hosting(client);
        parser.chunked_or_length(); //will set error state if it fails

    }
    if (parser.get_state() == PS_ERROR){
        std::cout << parser.error_code() << std::endl;
        std::cout << "Send error response" << std::endl;
        return 1;
    }
    parser.process();
    parser.print_result();

    if(parser.is_complete())
    
        std::cout << "===========First Parsing FAILED =================\n" << std::endl;

    //std::cout << parser.get_raw()<< std::endl;

    std::cout << "===========SECOND Parsing START=================\n" << std::endl;
    //Parse second get request
    parser.reset();   /// THIS LINE IS VERY IMPORTANT
    parser.feed(request.data(), request.size());
    parser.process();
    if (parser.get_state() == PS_HEADERS_COMPLETE){
        //virtual_hosting(client);
        parser.chunked_or_length(); //will set error state if it fails

    }
    if (parser.get_state() == PS_ERROR){
        std::cout << parser.error_code() << std::endl;
        std::cout << "Send error response" << std::endl;
        return 1;
    }
    parser.process();
    parser.print_result();

    if(parser.is_complete())
        std::cout << "===========Second Parsing Is Complete=================\n" << std::endl;
    else
        std::cout << "===========Second Parsing FAILED =================\n" << std::endl;





  
        //serve_request(cli); //http request is RFC syntax and format ok. //routing -> Check if Request fits the config rules, location blocks, files exist etc. //Serve CGI or Static BODY

}


// void serve_request(Client& cli)
// {

    
//     get_target_path(cli);

//     HttpRequest::ResourceType type = resolve_target(cli);

//     CgiHandler::isCgiRequest(parser._req.path) //check uri extension for .py

//     switch (type) { 
//         case RES_STATIC_FILE:
//             serve_static_file(cli, target_path);
//             break;

//         case RES_CGI_SCRIPT:
//             execute_cgi(cli, target_path, loc);
//             break;

//         case RES_DIRECTORY:
//             handle_directory(cli, target_path, loc);
//             break;

//         case RES_HANDLED_OR_ERROR:
//             // resolve_resource already set error response (e.g., 404, 405) or redirect
//             break;
//     }


// 	{	
// 		if(CgiHandler::validateCgiFiles(cli) != 200){
//             return 0;
//         }
//         CgiHandler::runCGI(cli);
//     }
//     else // == static file
//         //put static file into req body
//         //add header
//         //respond by setting clientSocket fd to EPOLLOUT. This will trigger eventloop function handleClientWrite!
// }

/*
	1. Routing. Check Uri path against servers{} location blocks in config file
		locationBlock = findLocationBlock(ServerBlock, ) 
	2. Check if request method is allowed in the block
	3. Create actual Filepath using root + URI path
		std::string fullPath = root(from config file) + cli.parser._req.path; //full path to file on disk
	4. Check if the Filepath matches an existing file
		- check for file or directory
		-> if its a directory: exit and handle directory!*\

    What Kinds of Targets Can Be Requested?
        1. Regular Static Files
            - Action: Open file, read content, determine MIME type (via extension), send 200 OK.
        2. CGI Scripts / Executables
            - Fork/exec the script, pipe the request body to stdin, capture stdout, and parse the output into an HTTP response.
        3. Directories 
            - URIs pointing to folders (e.g., /, /images/, /docs)
            - Action: 
                - Look for configured index files (e.g., index.html). If found, treat as a static file or CGI.
                - If URI doesn't end with /, send 301 Moved Permanently (redirect to path/).
                - If no index file and autoindex on;, generate an HTML directory listi
                - If no index and autoindex off;, send 403 Forbidden.
        4. Upload/deletion 
            - Paths meant for file creation (POST upload) or deletion (DELETE targets).
            - Action: Write to disk or unlink() the file rather than serving content.
*/
// bool HttpRequest::routing(){

//     if(!resolvepath){
//         std::cout << "DsikPath not found Error" << std::endl;
//         return;
//     }
    
// }


// bool HttpRequest::resolvepath(){

    
// }


