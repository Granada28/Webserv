#include "Client_t.hpp"


bool Client::is_method_allowed(const LocationBlock* loc)
{
    // No matching location -> use server/default behavior.
    // Adjust this depending on how your default location is represented.

    const std::vector<std::string>* allowed_methods = nullptr;

    // 1. If location exists and defines its own methods, use them
    if (loc != nullptr && !loc->methods.empty()) {
        allowed_methods = &loc->methods;
    }
    // 2. Otherwise check serverblock for default methods
    else if (!this->serverBlock->defaultMethods.empty()) { //check not necesary: cli.serverBlock != nullptr && 
        allowed_methods = &this->serverBlock->defaultMethods;
    }
    // 3. Still no allowed methods found
    if (allowed_methods == nullptr) {
        return this->parser._req.method == "GET"; //ginx/HTTP server semantics typically default to allowing standard read-only requests (GET)
    }

    // Check if the requested method exists in the resolved allowed list
    std::vector<std::string>::const_iterator it = std::find(
        allowed_methods->begin(),
        allowed_methods->end(),
        this->parser._req.method
    ); 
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



const std::string& get_cleanLocationRoot(const LocationBlock& loc){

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
        const std::string& cleanRoot = get_cleanLocationRoot(*loc); //can take server root if loc has no root
        this->parser._req.targetPath = cleanRoot + this->parser._req.path;
        return true;
    }
    if(this->serverBlock->root.empty()){
        //No loc root, but server root exists
        this->parser._req.targetPath = this->serverBlock->root + this->parser._req.path;
        return true;
    }
    std::cout << "Error get_target_path: No root given for server nor location block" << std::endl;
    return false; //500s erver misonfiguration: Server OR location need a root!
}


void Client::resolve_target(const LocationBlock* loc)
{
   //decide what fiile type target is
   // check if rules in loc block are sufficient to allow the request to be processed
   // if not, set Resourcetype to Err and send response 
}

void serve_target(Client& cli)
{
    const LocationBlock* loc = Config::findMatchingLocation(*cli.serverBlock, cli.parser._req.path); // returns default one if no match was found

    if (!cli.is_method_allowed(loc))
        return; // 405
    // 1. Routing. Check Uri path against servers{} location blocks in config file
    if (!cli.get_target_path(loc))
        return; // 500 / appropriate error already set

    // 2. Resolve filesystem object
    cli.resolve_target(loc);

    ResourceType type = cli.parser._req._type;

    switch (type) { 
        case RES_STATIC_FILE:
            serve_static_file(cli, target_path);
            break;

        case RES_CGI_SCRIPT:
            execute_cgi(cli, target_path, loc);
            break;

        case RES_DIRECTORY:
            handle_directory(cli, target_path, loc);
            break;

        case RES_HANDLED_OR_ERROR:
            break; // resolve_targetalready set error response (e.g., 404, 405) or redirect
    }
}