//main.cpp

#include "Client.hpp"
#include "Config.hpp"
#include "HttpParser.hpp"
#include "cgi_files/Cgi.hpp"
#include <sys/socket.h>

//g++ config.cpp httpParser.cpp client.cpp main.cpp important.cpp 


int main() //SOll wie HandleClient functionieren, identisch ab parser.feed(request.data(), request.size());
{    
    const Config config = Config::setup_test();
    Client cli(-1, 8080, config); //fd,port,configfile
    
    //std::set<Client*> _active_cgis; // This must be a member of the Server class in a real implementation, but for testing we can keep it here.

    std::string request =
    "\r\n"
    "GET /../index.html?ThisIsAQuery HTTP/1.1\r\n" //this will find no location block and take the root from server block: "." which will resolve in full path ./index.html
    "Host: example.com\r\n"
    "User-Agent: test-client\r\n"
    "Accept: text/html\r\n"
    "Content-Length: 5\r\n"
    "\r\n\r\n"
    "Hello"
    "\r\n"
    "POST /cgi-bin/helloworld.py?input=Hello+World+from_query HTTP/1.1\r\n" //this will find the location block /cgi-bin witch loc.root = "./cgi-bin" which reolves to full path ./cgi-bin/helloworld.py
    "Host: example.com\r\n"
    "User-Agent: test-client2\r\n"
    "Accept: text2/html\r\n"
    "Content-Length: 29\r\n"
    "\r\n\r\n"
    "Hello World from Request Body"
    ;
    
    // std::string request =
    // "GET / HTTP/1.1\r\n"
    // "Host: localhost:9001\r\n"
    // "Connection: keep-alive\r\n"
    // "Cache-Control: max-age=0\r\n"
    // "sec-ch-ua: \"Chromium\";v=\"154\", \"Google Chrome\";v=\"154\", \"Not A(Brand\";v=\"99\"\r\n"
    // "sec-ch-ua-mobile: ?0\r\n"
    // "sec-ch-ua-platform: \"Linux\"\r\n"
    // "Upgrade-Insecure-Requests: 1\r\n"
    // "User-Agent: Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/154.0.0.0 Safari/537.36\r\n"
    // "Accept: text/html,application/xhtml+xml,application/xml;q=0.9,image/avif,image/webp,image/apng,*/*;q=0.8,application/signed-exchange;v=b3;q=0.7\r\n"
    // "Sec-Fetch-Site: none\r\n"
    // "Sec-Fetch-Mode: navigate\r\n"
    // "Sec-Fetch-User: ?1\r\n"
    // "Sec-Fetch-Dest: document\r\n"
    // "Accept-Encoding: gzip, deflate, br, zstd\r\n"
    // "Accept-Language: de-DE,de;q=0.9,en-US;q=0.8,en;q=0.7,es;q=0.6,pt;q=0.5\r\n"
    // "\r\n";

    //HttpParser parser(1);
    HttpParser& parser = cli.getParser(); //to fit naming convetion in other files
    

    //LOOP INSISDE handleClient() function in Server.cpp
    parser.feed(request.data(), request.size());
    //std::cout << "\n========== Start Processing Request ==========\n";
    while (true)
    {
        parser.process();
        // Fatal parse error

        if (parser.get_state() == PS_ERROR)
        {
            std::cout << parser.error_code() << '\n';
            std::cerr << "[ERROR] HTTP Request Parsing Failed at Request Line" << std::endl;
            std::cerr << "[ERROR] Request Line: " << request << std::endl;
            std::cout << "[ERROR] Send error response\n";
            return 1;
        }
        if (parser.get_state() == PS_HEADERS_COMPLETE)
        {
            if(!cli.virtual_hosting()){
                std::cout << parser.error_code() << '\n';
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Virtual Hosting" << std::endl;
                std::cout << "Send error response\n";
                return 1;
            }
            parser.chunked_or_length();
            if (parser.get_state() == PS_ERROR)
            {
                std::cout << parser.error_code() << '\n';
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Chunked or Length" << std::endl;
                std::cout << "Send error response\n";
                return 1;
            }
            continue;// Continue parsing the body.
        }
        if (parser.get_state() == PS_COMPLETE)
        {
            // std::cout << "[DEBUG] Request complete. Serving target...\n" << std::endl;
            serve_target(cli);  //should belong to Server Class //function is now inside important.cpp

            // if (client.is_closed())
            //     return;
            //parser.print_result();
            parser.reset();
            std::cout << "\n========== Finished Processing one Request ==========\n\n\n";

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







    // // std::cout << test<< std::endl;                                   //🚧 
    // if (CgiHandler::static_or_cgi(cli.parser.request.path)) //check uri extension for .py
	// {	
	// 	if(CgiHandler::validateCgiFiles(cli) != 200){
    //         printf("Error from validateCgiFiles()");
    //         return 0;
    //     }
    //     printf("save return from validate cgi function, now calling runCGI()\n");
    //     CgiHandler::runCGI(cli);
    // }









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
		std::string fullPath = root(from config file) + cli.parser.request.path; //full path to file on disk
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


