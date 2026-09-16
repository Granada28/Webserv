#include "../include/cgi.hpp"


// Content-Type: Header must have MIME type in the format: type/subtype (cannot be empty or splitted by whitespaces)
// optional: "; parameter=value" (e.g., "text/html; charset=utf-8")
// the value to the "content-type" key has no leading or trailing whitespaces, but further checks are needed like " \t" around ; or inside the media-type
// Notice: ct is expected to be passed without leading or trailing whitespaces!
bool CgiHandler::isValidContentType(const std::string& ct) {
    if (ct.empty())
        return false;

    // Isolate MIME media-type (everything before ;)
    std::string media_type;
    size_t semicolon = ct.find(';');
    if(semicolon == std::string::npos) // in case of eg ct = "text/html"
        media_type = ct;
    else
       media_type = ct.substr(0, semicolon);
    if (media_type.empty()) // in case of ct = "; charset=utf-8"
        return false;

    // Format media-type: get rid of trailing whitespaces (before ;)
    size_t end = media_type.find_last_not_of(" \t"); //end will never be npos because !media_type.empty() and ct was passed without whitespaces, so mediatype must contain characters at this point. But if desired check: if (end == std::string::npos); return false;
    media_type = media_type.substr(0, end + 1);

    // No whitespace allowed inside the type/subtype token itself
    if (media_type.find_first_of(" \t") != std::string::npos)
        return false;

    // media type Must have '/' separating type and subtype, not at the start or end
    size_t slash = media_type.find('/');
    if (slash == std::string::npos || slash == 0 || slash == media_type.size() - 1) //slash == 0 catches "/"
        return false;

    // Ensure there is only one '/' in the media-type
    if (media_type.find('/', slash + 1) != std::string::npos) // catches  "text//html"
        return false;

    /*
    What about fact that "te"xt/html" is not covered?
    - RFC 9110 specifies that type and subtype must be HTTP token characters (no control chars, separators, or delimiters).
    - but for scope of 42 project it should be ok. Otherwise need to implement validating token characters via a full lookup table (overkill, not the focus of project).
    */

    return true;
}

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