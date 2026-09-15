#include <string>
#include "../include/HttpParser.hpp"
#include "../include/Server.hpp"


bool has_header(const HttpRequest& req, const std::string& header) const{}



std::map<std::string, std::string> create_env(const HttpRequest& req) const{
    std::map<std::string, std::string> env;
    
    env["REQUEST_METHOD"] = req.getMethod();
    env["QUERY_STRING"] = req.getQuery();
    env["SCRIPT_FILENAME"] =
    env[""] =
    env[""] =
    env[""] =
    env[""] =
    env["REDIRECT_STATUS"]   = "200"; // only for php-cgi

    if(req.method = "POST"){
        env["CONTENT_LENGTH"] = std::to_string(req.body.size()) //safer than relying on Header from Request
        
        //CGI specification (RFC 3875 § 4.1.3): "The CONTENT_TYPE variable ... must be set to the MIME type of the entity body, or not set if the body is not present."
        //get content type from req if possible
        if (!req.content_type.empty()) {
            env["CONTENT_TYPE"] = req.content_type;
        }
        //if no conent type is set, but request has a body,  RFC says I should set it to application/octet-stream (RFC 2046 (MIME), RFC 2616 (HTTP/1.1), Section 7.2.1:)
        else if((!req.getBody().empty()){
            env["CONTENT_TYPE"] = "application/octet-stream"
        }


    }

    //not sure
    env["PATH_INFO"] =

    //Hardcode
    env["GATEWAY_INTERFACE"] = "CGI/1.1";
    env["SERVER_PROTOCOL"] = "HTTP/1.1";

    return env;
    
}

//called from respond() to execute CGI Script
//unsure about return type.
//Per RFC Scripts produce std output wih a CGI Header+empty line + response body
//To decide weather to return CGI response or full HTTP Response back tp respond() function
void execute_cgi(const HttpRequest& req)
{
    //convert HTTP Request data to env for child
    //use map first. convert to char** for execve later
    std::map<std::string, std::string> envMap = create_env(req);

}


//called from respond() to check extensions
bool is_cgi_req(const std::string& path){
    const std::string ext = ".py";
    if (path.length() >= ext.length()) {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
        }
    return false;       
}