#include "../../include/cgi.hpp"

// RFC 3875: Location must be either an absolute path ("/path") or an absolute URI ("scheme://...")
// Notice: location is expected to be passed without leading or trailing whitespaces!
bool CgiHandler::isValidLocation(const std::string& location) {
    if (location.empty())
        return false;

    // No raw whitespace allowed in URIs
    if (location.find_first_of(" \t\r\n") != std::string::npos)
        return false;

    // Local absolute path redirect: e.g., "/index.html" or "/users/login"
    if (location[0] == '/')
        return true;

    // Absolute URI redirect: must contain "://" and have a scheme before it (e.g. "http://")
    size_t scheme_pos = location.find("://");
    if (scheme_pos != std::string::npos && scheme_pos > 0)
        return true;

    return false;
}

