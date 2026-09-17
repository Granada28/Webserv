

Suppose these are true:
    - isCgiRequest(const std::string& uri) == true
    - validateCgiFiles(std::string& fullpath, const Client& client) == true (CGI Files exist with correct persmission)

My function startProcess(const HttpRequest& req, const Client& client);
    - gets a fully parsed HTTP CGI Request
    - gets a correctly setup Client

Will my CGI Workflow work and produce a valid HTTP Response?
    -> Test with CGI conform calc.py Script
    -> Test with wrongcalc.py that does not produce RFC CGI conform output

