#include "../../include/cgi.hpp"

//Routing functions to validate CGI Files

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