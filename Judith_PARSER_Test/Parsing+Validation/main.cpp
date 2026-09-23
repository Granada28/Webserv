//main.cpp

//#include "valid.hpp"
#include "Client_t.hpp"
//#include "setup.hpp"


int main()
{    
    const Config config = setup_test();
    Client cli(-1, 8080, config); //fd,port,configfile
    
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

    //HttpParser parser(1);
    HttpParser& parser = cli.parser; //to fit naming convetion in other files

    parser.feed(request.data(), request.size());
    while (true)
    {
        parser.process();
        // Fatal parse error

        if (parser.get_state() == PS_ERROR)
        {
            std::cout << parser.error_code() << '\n';
            std::cout << "Send error response\n";
            return 1;
        }
        if (parser.get_state() == PS_HEADERS_COMPLETE)
        {
            if(!cli.virtual_hosting()){
                std::cout << parser.error_code() << '\n';
                std::cout << "Send error response\n";
                return 1;
            }
            parser.chunked_or_length();
            if (parser.get_state() == PS_ERROR)
            {
                std::cout << parser.error_code() << '\n';
                std::cout << "Send error response\n";
                return 1;
            }
            continue;// Continue parsing the body.
        }
        if (parser.get_state() == PS_COMPLETE)
        {
            //serve_request(client);

            // if (client.is_closed())
            //     return;
            parser.print_result();
            parser.reset();

            // If reset() leaves another complete/incomplete request
            // in _raw, process() will parse it immediately.
            // if (!parser.has_unparsed_data())
            //     break;

            continue;
        }
        break;
    }













  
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


