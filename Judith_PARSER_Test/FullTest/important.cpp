#include "Client.hpp"
#include "Config.hpp"

/*
    ** Finds the most specific LocationBlock matching the requested URI (cli.getParser()._req.path) using the client’s assigned ServerBlock (or falls back to a default block).
    ** Verifies if the request method is allowed for the given location.
    ** Resolves the target path based on the location or Server root and the requested URI.
    ** important: resolve_target() checks if file exists and what type it is
    ** Serves Request depending on the resolved ResourceType (static file, CGI script, directory, uploador error)

*/


void serve_target(Client& cli)
{
  const LocationBlock* loc = Config::findMatchingLocation(cli.getServerBlock(), cli.getParser()._req.path); // returns default one if no match was found

  if (!cli.is_method_allowed(loc))
    return; // 405
  // 1. Routing. Check Uri path against servers{} location blocks in config file
  if (!cli.get_target_path(loc))
    return; // 500 / appropriate error already set
  

  std::cout << "[DEBUG] Resolved target path: " << cli.targetPath() << std::endl;

  // 2. Resolve filesystem object
  cli.resolve_target(loc, cli.targetPath()); 

  ResourceType type = cli.getResourceType();
  std::cout << "[DEBUG] Resolved target type: " << type << ". INFO:  0 Static,1 CGI, 2 Directory,3 Handeled or error" << std::endl;

  std::cout << "[DEBUG] HELLO "<< std::endl;

  switch (type) { 
    case RES_STATIC_FILE:
      std::cout << "Serving static file: " << cli.targetPath() << std::endl;
      //serve_static_file(cli, targetPath, loc);
      break;

    case RES_CGI_SCRIPT:
      std::cerr << "[DEBUG] HELLO "<< std::endl;
      std::cout << "Executing CGI script: " << cli.targetPath() << std::endl;
      std::cerr << "[DEBUG] Calling runCgi() for CGI script: "" << cli.targetPath() "<< std::endl;
      //cli.runCgi();
      break;

    case RES_DIRECTORY:
      std::cout << "Handling directory: " << cli.targetPath() << std::endl;
      //handle_directory(cli, target_path, loc);
      break;
    case RES_UPLOAD:
      std::cout << "Handling file upload: " << cli.targetPath() << std::endl;
      //handle_upload(cli, target_path, loc);
      break;

    case RES_ERROR:
      std::cout << "Request not valid after resolveTarget. Status: " 
                << cli.statusCode() << " " << std::endl;
      break; // resolve_targetalready set error response (e.g., 404, 405) or redirect
  }
}

void Client::resolve_target(const LocationBlock* loc, const std::string& target_path)
{
   // decide what fiile type target is
   // check if rules in loc block are sufficient to allow the request to be processed
   // if not, set Resourcetype to Err and send response 

    struct stat st; //very usefullinux 

    // Default state
    _type = RES_ERROR;
    _statusCode = 403;

    // --------------------------------------------------
    // 1. Check that the target exists / is accessible
    // --------------------------------------------------
    if (stat(target_path.c_str(), &st) != 0)
    {
        if (errno == ENOENT){           // File or directory does not exist
            // === UPLOAD HANDLING ===
            // If the target doesn't exist, but it's a POST/PUT and upload is permitted
            // (e.g. loc->upload_enable or non-empty loc->upload_store)
            if ((_parser._req.method == "POST" || _parser._req.method == "PUT") 
                && loc != NULL && !loc->uploadPath.empty()) // adjust to your LocationBlock member
            {
                _statusCode = 200;
                _type = RES_UPLOAD;
                _targetPath = target_path;
                return;
            }
             _statusCode = 404;
        }
        else if (errno == EACCES){      // Permission denied
            _statusCode = 403;
        }
        else{ // Unexpected filesystem error
            _statusCode = 500;
        }
        //send_response(*this, parser._req.statusCode); 
        return;
    }
    // --------------------------------------------------
    // 2. Target is a directory
    // --------------------------------------------------
    if (S_ISDIR(st.st_mode))
    {
        _statusCode = 200;
        //need to add logic here to check if index file exists in directory, if not, check autoindex, if not, send 403 forbidden
        // === TRAILING SLASH REDIRECT ===
        // ===  DIRECTORY INDEX CHECK ===
        // If no index file was found, verify if autoindex is permitted
        // No index file and autoindex is OFF -> 403 Forbidden
        _type = RES_DIRECTORY;
        return;
    }

    // --------------------------------------------------
    // 3. Target is a regular file
    // --------------------------------------------------
    if (S_ISREG(st.st_mode))
    {
        // if GET, file must be readable, but I can check this inidvidually
        
        _statusCode = Client::checkCgiRequest(loc); //check uri extension for .py
        std::cout << "[DEBUG] checkCgiRequest returned status code: " << _statusCode << std::endl;
	    if(_statusCode == 200){//is valid cgi request
          _type = RES_CGI_SCRIPT;
        }
        else if(_statusCode == 0){ //not a cgi request, no .py or .cgi extension
          _type = RES_STATIC_FILE;
          //need to add logic here to check if file is readable, if not, send 403 forbidden
          std::cout << "[DEBUG] Resolved target is a regular file: " << target_path << std::endl;
        }
        return; //error status code set
    }

    // --------------------------------------------------
    // 4. Anything else
    // --------------------------------------------------
    // Socket, FIFO, device, etc.
    // send_response(*this, parser._req.statusCode); //403 forbidden
}

