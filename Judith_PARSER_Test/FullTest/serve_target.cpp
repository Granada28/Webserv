#include "Client_t.hpp"


bool Client::is_method_allowed(const LocationBlock* loc)
{
    // No matching location -> use server/default behavior.
    // Adjust this depending on how your default location is represented.
    std::cout << "[DEBUG] Inside is_method_allowed" << std::endl;
    std::cout << "[DEBUG] Location pointer is " << loc << std::endl;

    const std::vector<std::string>* allowed_methods = nullptr;

    // 1. If location exists and defines its own methods, use them
    if (loc != nullptr && !loc->methods.empty()) {
        allowed_methods = &loc->methods;
    }
    // 2. Otherwise check serverblock for default methods
    else if (!this->serverBlock->defaultMethods.empty()) { //check not necesary: cli.serverBlock != nullptr && 
        std::cout << "[DEBUG] Using server methods from server block" << std::endl;
        allowed_methods = &this->serverBlock->defaultMethods;
    }
    // 3. Still no allowed methods found
    if (allowed_methods == nullptr) {
        std::cout << "[DEBUG] No allowed methods found in location or server block. Defaulting to allow GET." << std::endl;
        std::cout << "[DEBUG] Compare is request method == \"GET\". Bool: " << (this->parser._req.method == "GET") << std::endl;
        return this->parser._req.method == "GET"; // Default to allowing GET if no methods are specified
    }

    // Check if the requested method exists in the resolved allowed list
    std::vector<std::string>::const_iterator it = std::find(
        allowed_methods->begin(),
        allowed_methods->end(),
        this->parser._req.method
    ); 
    std::cout << "[DEBUG] Method " << this->parser._req.method << " is " << (it != allowed_methods->end() ? "allowed" : "not allowed") << std::endl;
    return it != allowed_methods->end(); //true if method is allowed, false otherwise
}


bool checkextension(const std::string& path, const std::string& ext){

    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;       
}



const std::string get_cleanLocationRoot(const LocationBlock& loc){

    // Only call this function if loc has a root
    // Assume following logic with all paths are normalized and every location has a path.
    // In your configuration syntax (borrowed from Nginx): every location block must have a path
    std::string cleanRoot = loc.root;

    // Check if root ends with loc->path (e.g. "/var/www/cgi-bin" and "/cgi-bin") And erase the location path from the root
    if(loc.path != "/" &&
        cleanRoot.length() >= loc.path.length() &&
        cleanRoot.compare(cleanRoot.length() - loc.path.length(), loc.path.length(), loc.path) == 0) //With paths normalized to start with / and end without /, Because your normalizer guarantees loc->path starts with / (i.e. "/bin"), "/var/www/cabin" does not end with "/bin" (cabin $\neq$ /bin).
    {
       cleanRoot.erase(cleanRoot.length() - loc.path.length());
    }
    return cleanRoot;
}

bool Client::get_target_path(const LocationBlock* loc)
{
    //need to check for root in ServerBlock and LocationBlock. If both are empty, return 500 server misconfiguration error

    if(loc && !loc->root.empty()){
        const std::string cleanRoot = get_cleanLocationRoot(*loc); //can take server root if loc has no root
        this->parser._req.targetPath = cleanRoot + this->parser._req.path;
        std::cout << "[DEBUG] Found location root: " << cleanRoot << std::endl;
        return true;
    }
    if(!this->serverBlock->root.empty()){
        //No loc root, but server root exists
        this->parser._req.targetPath = this->serverBlock->root + this->parser._req.path;
        std::cout << "[DEBUG] Found Server root: " << this->serverBlock->root << std::endl;
        return true;
    }
    std::cout << "[DEBUG] Error get_target_path: No root given for server nor location block" << std::endl;
    return false; //500s erver misonfiguration: Server OR location need a root!
}


void Client::resolve_target(const LocationBlock* loc, const std::string& target_path)
{
   //decide what fiile type target is
   // check if rules in loc block are sufficient to allow the request to be processed
   // if not, set Resourcetype to Err and send response 

    struct stat st; //very usefullinux 

    // Default state
    parser._req._type = RES_HANDLED_OR_ERROR;

    // --------------------------------------------------
    // 1. Check that the target exists / is accessible
    // --------------------------------------------------
    if (stat(target_path.c_str(), &st) != 0)
    {
        if (errno == ENOENT)
        {
            // File or directory does not exist
            parser._req.statusCode = 404;
            parser._req.reason = "Not Found";
        }
        else if (errno == EACCES)
        {
            // Permission denied
            parser._req.statusCode = 403;
            parser._req.reason = "Forbidden";
        }
        else
        {
            // Unexpected filesystem error
            parser._req.statusCode = 500;
            parser._req.reason = "Internal Server Error";
        }

        return;
    }

    // --------------------------------------------------
    // 2. Target is a directory
    // --------------------------------------------------
    if (S_ISDIR(st.st_mode))
    {
        parser._req._type = RES_DIRECTORY;
        return;
    }

    // --------------------------------------------------
    // 3. Target is a regular file
    // --------------------------------------------------
    if (S_ISREG(st.st_mode))
    {
        // If the location has CGI configured,
        // treat the file as a CGI script.
        if (loc && !loc->cgiPath.empty())
        {
            parser._req._type = RES_CGI_SCRIPT;
            return;
        }

        parser._req._type = RES_STATIC_FILE;
        return;
    }

    // --------------------------------------------------
    // 4. Anything else
    // --------------------------------------------------
    // Socket, FIFO, device, etc.
    parser._req.statusCode = 403;
    parser._req.reason = "Forbidden";
}


void serve_target(Client& cli)
{
    const LocationBlock* loc = Config::findMatchingLocation(*cli.serverBlock, cli.parser._req.path); // returns default one if no match was found

    if (!cli.is_method_allowed(loc))
        return; // 405
    // 1. Routing. Check Uri path against servers{} location blocks in config file
    if (!cli.get_target_path(loc))
        return; // 500 / appropriate error already set
    

    const std::string& target_path = cli.parser._req.targetPath;
    std::cout << "[DEBUG] Resolved target path: " << target_path << std::endl;
    
    // 2. Resolve filesystem object
    cli.resolve_target(loc, target_path); 

    ResourceType type = cli.parser._req._type;
    std::cout << "[DEBUG] Resolved target type: " << type << ". INFO:0 Static,1 CGI, 2 Directory,3 Handeled or error" << std::endl;

    switch (type) { 
        case RES_STATIC_FILE:
            std::cout << "Serving static file: " << target_path << std::endl;
            //serve_static_file(cli, targetPath, loc);
            break;

        case RES_CGI_SCRIPT:
            std::cout << "Executing CGI script: " << target_path << std::endl;
            //execute_cgi(cli, target_path, loc);
            break;

        case RES_DIRECTORY:
            std::cout << "Handling directory: " << target_path << std::endl;
            //handle_directory(cli, target_path, loc);
            break;

        case RES_HANDLED_OR_ERROR:
            std::cout << "Request already handled or error occurred. Status: " 
                      << cli.parser._req.statusCode << " " 
                      << cli.parser._req.reason << std::endl;
            break; // resolve_targetalready set error response (e.g., 404, 405) or redirect
    }
}