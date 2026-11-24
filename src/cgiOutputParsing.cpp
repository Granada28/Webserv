#include "Cgi.hpp"
#include "Client.hpp"

// ────────────────────────────────────────────────────────────────────────
//  String-helper functions (file-local)
// ────────────────────────────────────────────────────────────────────────

// Converts a string to lowercase (for case-insensitive header keys)
static std::string to_lower(std::string s) {
    for (std::string::size_type i = 0; i < s.size(); ++i) {
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] = static_cast<char>(s[i] + ('a' - 'A'));
    }
    return s;
}

// Removes leading and trailing whitespace characters
static std::string trim(const std::string &s) 
{
  size_t start = s.find_first_not_of(" \t\r\n");
  if (start == std::string::npos)
    return "";
  size_t end = s.find_last_not_of(" \t\r\n");
  return s.substr(start, end - start + 1);
}

//called from cgi_HeaderBlock_parsing() IF the cgi response provided a Status: Header
//Per RFC 3875 (Section 6.2.1), the Status: header from a CGI script is optional, not mandatory.
//check if status is valid and save it in struct CgiResponse
bool CgiHandler::isValidStatus(CgiResponse& cgi_response, const std::string& value){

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
//empty keys are invalid. For example a line like "content-length : 123" is invalid because the key is empty. The value can be empty, but not the key. For example "content-length: " is valid and means content-length = 0
bool CgiHandler::isValidKey(const std::string& key){

    if (key.empty())
        return false; // ": value" with no key is invalid

    // RFC 7230: No whitespace allowed before the colon
    if (key[key.size() - 1] == ' ' || key[key.size() - 1] == '\t') {
        return false;
    }
    for (size_t i = 0; i < key.size(); ++i) {
        char c = key[i];

        bool valid =
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '!' || c == '#' || c == '$' ||
            c == '%' || c == '&' || c == '\'' ||
            c == '*' || c == '+' || c == '-' ||
            c == '.' || c == '^' || c == '_' ||
            c == '`' || c == '|' || c == '~';

        if (!valid)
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


void CgiHandler::parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers){
    std::map<std::string, std::string>::const_iterator it = headers.find("connection");
    if (it != headers.end()) {
        if (it->second == "keep-alive") {
            keep_alive = true;
        } else if (it->second == "close") {
            keep_alive = false;
        }
    }
    else
        keep_alive = true; // Default to keep-alive if not specified
    }
    

// called from  isValidcgi_output()
// Empty Headers: Under both HTTP and CGI specifications, empty header values are syntactically valid in general, with 3 specific exceptions:  Content-Type + Location + Status Header
// Each header line must contain a colon (:). Header names cannot contain spaces.
// Status Header must begin with a 3-digit integer (Status: 400 Bad Request).
//The RFC HTTP Response specification requires CRLF (\r\n) as line delimiters.
// line delimiter:
/*
    Problem: Some scripts emit \n instead of \r\n. 
    I need to check for \r after getline stripped away \n automatically and take away \r manually.
*/
bool CgiHandler::parseHeaders(CgiResponse& cgi_response, const std::string& HeaderBlock){

    std::istringstream stream(HeaderBlock);
    std::string line;
    std::cout << "[DEBUG] block=[" << HeaderBlock << "] size=" << HeaderBlock.size() << std::endl;
    //populate header map of cgiResponse struct
    while (std::getline(stream, line)) {

        //strip remaining \r if initial line was "Content-Type: text/html\r\n"
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if (line.empty()) 
            break; //means Header Block ended here

        // We don't support obsolete header folding. If line begins with ' ', reject it!
        if (line[0] == ' ' || line[0] == '\t'){
            std::cerr << "[ERROR] CGI emitted invalid header with leading whitespace (obs-fold)\n";
            return false; // Malformed header folding -> 502
        }

        // Header must contain ':'.
        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) {
            std::cout << "[ERROR CGI Parsing] Malformed Header Line: " << line << std::endl;
            return false; // Malformed header syntax -> 502
        }

        //key
        std::string key = to_lower(line.substr(0, colon));
        if(!CgiHandler::isValidKey(key)){
            std::cout << "[ERROR CGI Parsing] Invalid Header Key: " << key << std::endl;
            return false;
        }

        //value
        std::string val = trim(line.substr(colon + 1)); //value can have whitespaces, trim them

        // Special check for CGI Header: "Status" //no need to check for duplicate Status, content length/type
        if (key == "status") {
            if(!CgiHandler::isValidStatus(cgi_response, val)){
                std::cout << "[ERROR CGI Parsing] Invalid Status Header value: " << val << std::endl;
                return false;
            }
            continue; //dont store Status: in header map
        }
        cgi_response.cgi_headers[key] = val;
    }
    std::cout << "[DEBUG] map size=" << cgi_response.cgi_headers.size() << std::endl;
    CgiHandler::parseKeepAlive(cgi_response.cgi_keep_alive, cgi_response.cgi_headers);
	
    // RFC 3875 check: Must have at least Content-Type OR Location
    bool hasContentType = cgi_response.cgi_headers.find("content-type") != cgi_response.cgi_headers.end();
    bool hasLocation    = cgi_response.cgi_headers.find("location") != cgi_response.cgi_headers.end();
    
    if (!hasContentType && !hasLocation) {
        std::cout << "[ERROR CGI Parsing] Neither Content-Type nor Location Header was provided" << std::endl;
        return false; // Missing mandatory CGI directive -> 502
    }
    
    if (hasContentType && !CgiHandler::isValidContentType(cgi_response.cgi_headers["content-type"])) {
        std::cout << "[ERROR CGI Parsing] Content-Type Header was provided but is invalid" << std::endl;
        return false; // Missing mandatory CGI directive -> 502
    }
    
    if (hasLocation && !CgiHandler::isValidLocation(cgi_response.cgi_headers["location"])) { //Script Output provides Location Header in case of redirect (loacl/external)
        //Need more Logic here, if redirection is local, i need to handle this on the server!
        std::cout << "[DEBUG CGI Parsing] Location Header was provided but is invalid" << std::endl;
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

bool CgiHandler::splitHeadersBody(const std::string& raw_output, CgiResponse& cgi_response){

    // Find the end of header (== find the empty line). Scripts use \r\n or \n as line delimiter => "\r\n\r\n" or "\n\n" as empty line
    size_t header_end = raw_output.find("\r\n\r\n");
    size_t delim_len = 4;
    if (header_end == std::string::npos) {
        header_end = raw_output.find("\n\n");
        delim_len = 2;
    }
    
    // Invalid CGI output (no blank line separator found)
    if (header_end == std::string::npos)
        return false;

    std::cout << "[DEBUG CGI Parsing] CGI Output Header Block found. Header length: " << header_end << " bytes." << std::endl;
    cgi_response.cgi_headers_raw = raw_output.substr(0, header_end);

    size_t body_offset = header_end + delim_len;

	if (body_offset <= raw_output.size()) {
		cgi_response.cgi_body = raw_output.substr(body_offset);
		std::cout << "[DEBUG CGI Parsing] CGI Output Body found. body.size():" << cgi_response.cgi_body.size() << std::endl;
	} else {
	    cgi_response.cgi_body.clear();
	}

    return true;
}

//called from  cgi_to_http_response
bool CgiHandler::parseCgiOutput(CgiResponse& cgi_response, const std::string& raw_output){

    // std::cout << "[DEBUG CGI Parsing] Raw Output:" << std::endl << raw_output << std::endl;
    if (raw_output.empty()){
        std::cout << "[DEBUG CGI Parsing] Raw Output EMPTY" << std::endl;
        return false;
    }
    
    if(!CgiHandler::splitHeadersBody(raw_output, cgi_response))  
        return false; //invalid CGI output, send 502 Bad Gateway
        
    //Parse and validate HeaderBlock from cgi output
    if(!CgiHandler::parseHeaders(cgi_response, cgi_response.cgi_headers_raw))
        return false;
    std::cout << "[DEBUG CGI Parsing] headers OK"<< std::endl;

    // J Change: All bytes are parsed and live inside cgi_response now. NO need for raw_output anymore
    std::string().swap(cgi.raw_output);       
    
    return true;
}