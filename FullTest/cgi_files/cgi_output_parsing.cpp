#include "Cgi.hpp"
#include "../Client.hpp"

//called from cgi_HeaderBlock_parsing() IF the cgi response provided a Status: Header
//Per RFC 3875 (Section 6.2.1), the Status: header from a CGI script is optional, not mandatory.
//check if status is valid and save it in struct CgiResponse
bool CgiHandler::getValidStatus(CgiResponse& cgi_response, const std::string& value){

    // Must have at least 3 characters, and all first 3 must be digits
    if (value.size() < 3 ||
        !std::isdigit(static_cast<unsigned char>(value[0])) ||
        !std::isdigit(static_cast<unsigned char>(value[1])) ||
        !std::isdigit(static_cast<unsigned char>(value[2]))) {
        return false; // Malformed status header -> 502 Bad Gateway
    }

    // Character right after 3 digits must be whitespace (rejects "2000" or "200OK", or it can be end of string, no need to test)
    if (value.size() > 3 && value[3] != ' ' && value[3] != '\t') {
        return false;
    }

    // Extract the integer code
    cgi_response.cgi_statusCode = std::atoi(value.substr(0, 3).c_str());

    // (HTTP status codes are 100-599)
    if (cgi_response.cgi_statusCode < 100 || cgi_response.cgi_statusCode > 599) {
        return false;
    }

    //extract statusMessage after the statuscode if there is one 
    size_t msgStart = value.find_first_not_of(" \t", 3);
    if (msgStart == std::string::npos) {
        cgi_response.cgi_statusMessage = ""; // Leave the Reason Phrase Empty (Standard & Fully RFC Compliant)
    } else {
        cgi_response.cgi_statusMessage = value.substr(msgStart);
    }
    return true;
}

//called from  cgi_HeaderBlock_parsing()
//empty keys are invalid. For example a line like ": images/png"
bool CgiHandler::isValidKey(const std::string& key){

    if (key.empty()) {
        return false; // ": value" with no key is invalid
    }

    // RFC 7230: No whitespace allowed before the colon
    if (key[key.size() - 1] == ' ' || key[key.size() - 1] == '\t') {
        return false;
    }
    return true;

}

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

//The RFC HTTP Response specification requires CRLF (\r\n) as line delimiters.


// called from  isValidcgi_output()
// Empty Headers: Under both HTTP and CGI specifications, empty header values are syntactically valid in general, with 3 specific exceptions:  Content-Type + Location + Status Header
// Each header line must contain a colon (:). Header names cannot contain spaces.
// Status Header must begin with a 3-digit integer (Status: 400 Bad Request).
// line delimiter:
/*
    Problem: Some scripts emit \n instead of \r\n. 
    I need to check for \r after getline stripped away \n automatically and take away \r manually.
*/
bool CgiHandler::parseHeaderBlock(CgiResponse& cgi_response, const std::string& HeaderBlock){

    std::istringstream stream(HeaderBlock);
    std::string line;

    //populate header map of cgiResponse struct
    while (std::getline(stream, line)) {

        //strip remaining \r if initial line was "Content-Type: text/html\r\n"
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if (line.empty()) 
            break; //mean Header Block ended here

        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) {
            return false; // Malformed header syntax -> 502
        }

        //key
        std::string key = line.substr(0, colon);
        if(!CgiHandler::isValidKey(key))
            return false;
        // format key: rfc recommended, make everything lower case (Madatory for http 2 and 3)
        std::string lowerKey;
        for (size_t i = 0; i < key.size(); ++i) {
            lowerKey += std::tolower(static_cast<unsigned char>(key[i]));
        }

        //value
        size_t valStart = line.find_first_not_of(" \t", colon + 1); //first not of " " or "\t"
        std::string val = (valStart == std::string::npos) ? "" : line.substr(valStart);
        // format value: trim trailing spaces/tabs to avoid storing val == "text/html   " -> though RFC compliant, This would probably break server logics 
        size_t valEnd = val.find_last_not_of(" \t");
        if (valEnd != std::string::npos) {
            val = val.substr(0, valEnd + 1);
        } else {
            val.clear();
        } 

        // Special check for CGI Header: "Status"
        if (lowerKey == "status") {
            if(!CgiHandler::getValidStatus(cgi_response, val))
                return false;
            continue; //dont store Status: in header map
        }
        cgi_response.cgi_headers[lowerKey] = val;
    }

    // RFC 3875 check: Must have at least Content-Type OR Location
    bool hasContentType = cgi_response.cgi_headers.find("content-type") != cgi_response.cgi_headers.end();
    bool hasLocation    = cgi_response.cgi_headers.find("location") != cgi_response.cgi_headers.end();
    if (!hasContentType && !hasLocation) {
        return false; // Missing mandatory CGI directive -> 502
    }
    if (hasContentType && !CgiHandler::isValidContentType(cgi_response.cgi_headers["content-type"])) {
        return false; // Missing mandatory CGI directive -> 502
    }
    if (hasLocation || !CgiHandler::isValidLocation(cgi_response.cgi_headers["location"])) {
        return false; // Missing mandatory CGI directive -> 502
    }

    // Set default status code if the CGI script did not provide one
    if (cgi_response.cgi_statusCode == 0) { //true if script didnt provide status: Header (common)
        if (hasLocation) {  //means this is Client Redirection (Redirect Client to another URL). (Expected HTTP status: 302 Found)
            cgi_response.cgi_statusCode = 302;
            cgi_response.cgi_statusMessage = "Found";
        } else {
            cgi_response.cgi_statusCode = 200;  //if until this point cgi gave valid output, add status 200 OK
            cgi_response.cgi_statusMessage = "OK";
        }
    }
    return true;
}



//called from  cgi_to_http_response
bool CgiHandler::parseCgiOutput(Client& cli)
{
    // std::cout << "[DEBUG] Raw CGI Output received from script:\n" << cli.getCgiProcess().raw_output << std::endl;
    // Find the end of header (== find the empty line). Scripts use \r\n or \n as line delimiter => "\r\n\r\n" or "\n\n" as empty line
    size_t header_end = cli.getCgiProcess().raw_output.find("\r\n\r\n");
    size_t delim_len = 4;
    if (header_end == std::string::npos) {
        header_end = cli.getCgiProcess().raw_output.find("\n\n");
        delim_len = 2;
    }

    // Invalid CGI output (no blank line separator found)
    if (header_end == std::string::npos)
        return false;
    // std::cout << "[DEBUG] CGI Output Header Block found. Header length: " << header_end << " bytes." << std::endl;
    //populate cgi_response struct
    cli.getCgiProcess().cgi_response.cgi_body = cli.getCgiProcess().raw_output.substr(header_end + delim_len);

    //Parse and validate HeaderBlock from cgi output
    std::string cgi_HeaderBlock = cli.getCgiProcess().raw_output.substr(0, header_end); //Get Header part as string
    if(!CgiHandler::parseHeaderBlock(cli.getCgiProcess().cgi_response, cgi_HeaderBlock))
        return false;

    return true;
}




bool CgiHandler::isValidCgiOutput(std::string& cgi_output, CgiResponse& cgi_response, Client& cli){
    if (cgi_output.empty())
        return false;

    (void)cgi_response; // Avoid unused variable warning if not used in this function
    if (!CgiHandler::parseCgiOutput(cli))
        return false;

    return true;
}