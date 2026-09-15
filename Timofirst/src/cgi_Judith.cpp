#include <string>
#include "../include/HttpParser.hpp"
#include "../include/Server.hpp"


//called from  cgi_to_http_response
//I need to make sure the cgi headers have \r\n as newline characters
void norm_line_endings(std::string& headers){

}

// called from cgi_execute to convert the cgi response into a full http response
// add status line, Content-Length: Header, Connection: Header
// error checking of cgi output happens here aswell
/*
The HTTP specification strictly requires CRLF (\r\n) as line delimiters.
I need to normalize all CGI header line endings to \r\n before putting them in my http Response!
Note: Some scripts emit \n instead of \r\n, so your parser must accept both \r\n\r\n and \n\n as the header/body separator).
*/
std::string cgi_to_http_response(std::string& cgi_output)
{
    std::string http_response;
    
    // Find the end of header (== find the empty line)
    size_t header_end = cgi_raw.find("\r\n\r\n");
    size_t delim_len = 4;
    if (header_end == std::string::npos) {
        header_end = cgi_raw.find("\n\n");
        delim_len = 2;
    }

    // Invalid CGI output (no blank line separator found)
    if (header_end == std::string::npos) {
        return http_error_response(502);
    }
    std::string status_line = "HTTP/1.1 200 OK\r\n"; // default

    std::string cgi_headers = cgi_output.substr(0, header_end);
    if(delim_len == 2){//means cgi response has \n line endings. I need \r\n for Http
        norm_line_endings(cgi_headers);
    } 
    std::string cgi_body = cgi_raw.substr(header_end + delim_len);

    return http_response;
}

//called from cgi_execute
//reads Scripts output from the pipe chunkwise in raw bytes
std::string read_cgi_output(int fd_child_readend)
{
    std::string output;
    char buffer[4096]; // Read in chunks of 4 KB
    ssize_t bytes_read;
    
    // Loop until read() returns 0 (EOF) or -1 (error)
    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0) {
        output.append(buffer, bytes_read); //handles binary safety internally (it does not stop at null \0 bytes if you provide the length (bytes_read)).
    }
    if (bytes_read < 0) {
        perror("read");   // Handle read error ?
    }
    return output;
}

//called from execute_cgi to populate env[][]
std::map<std::string, std::string> create_env(const HttpRequest& req) const
{
    std::map<std::string, std::string> env;
    
    env["GATEWAY_INTERFACE"]= "CGI/1.1";
    env["SERVER_PROTOCOL"]  = "HTTP/1.1";
    env["REDIRECT_STATUS"]  = "200";        // only for php-cgi
    env["REQUEST_METHOD"]   = req.method;
    if(!req.uri.raw_query.empty())
        env["QUERY_STRING"] = req.uri.raw_query;
    else
        env["QUERY_STRING"] = "";   //Per RFC 3875 (CGI 1.1, Section 4.1.7): "The QUERY_STRING variable contains a URL-encoded search or parse string; it is not decoded by the server."
    env["SCRIPT_NAME"] = req.uri.path;
    env["SCRIPT_FILENAME"] =  "x"     //absolute path on disk, maybe pass it to the function
    env["PATH_INFO"] = "x" //need to reasearch more


    if(req.method == "POST"){
        env["CONTENT_LENGTH"] = std::to_string(req.body.size()) //safer than relying on Header from Request
        
        //CGI specification (RFC 3875 § 4.1.3): "The CONTENT_TYPE variable ... must be set to the MIME type of the entity body, or not set if the body is not present."
        //get content type from req if possible
        if (!req.content_type.empty()) {
            env["CONTENT_TYPE"] = req.content_type;
        }
        //if no conent type is set, but request has a body,  RFC says I should set it to application/octet-stream (RFC 2046 (MIME), RFC 2616 (HTTP/1.1), Section 7.2.1:)
        else if(!req.body().empty()){
            env["CONTENT_TYPE"] = "application/octet-stream";
        }
    }
    return env;
}

//called from respond() to execute CGI Script
//unsure about return type.
//Per RFC Scripts produce std output wih a CGI Header+empty line + response body
//To decide weather to return CGI response or full HTTP Response back tp respond() function
std::string execute_cgi(const HttpRequest& req)
{
    //convert HTTP Request data to env for child
    //use map first. convert to char** for execve() later
    std::map<std::string, std::string> envMap = create_env(req);

    //pipes are uni-directional => Either child OR parent writes to it.
    //Get: Only Child writes Script result to parent. Parent does not write to child. (Parent passed Query to Child via argv[), not via pipe]
    //POST: Both need to write to each other (Parent writes Body to Child, Child writes result back to Parent)
    //I always setup both pipes, because its not much complexity to close unnecesary pipes.
    int fd_child[2];  // Child writes -- parent reads CGI Response result //always needed
    int fd_parent[2]; // Parent writes -- child reads HTTP Body // only needed for POST

    if (pipe(fd_child) < 0 || pipe(fd_parent) < 0 ) {
        perror("pipe");
        return; // ❓
    }

    pid_t pid;
    pid = fork();
	if (pid < 0){
        close(fd_child[0]); close(fd_child[1]);
        close(fd_parent[0]);  close(fd_parent[1]);
        perror("fork");
		return; // ❓
    }

    if(pid == 0){//this is the child process. Parent has pid > 0

        //child must always write to pipe
        dup2(fd_child[1], STDOUT_FILENO);
        //direct child stdin to read from parent, in case of GET, stdin will be "ignored": parent closes write end immediatly, does not affect child
        dup2(fd_parent[0], STDIN_FILENO);

        //close all fds the Child will not use anymore
        close(fd_child[1]); close(fd_child[0]); close(fd_parent[0]); close(fd_parent[1]);

        //convert envMap to char**
        //setup argv[] with Query

        execve("path to script file on disk", argv, env);
        perror("execve");
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }

    //close fd the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)
    close(fd_child[1]); close(fd_parent[0]);
    
    //Only difference: Parent will write to Child if POST
    if (req.method == "POST" && !req.body.empty()) {
        write(fd_parent[1], req.body.data(), req.body.size());    //data is send to parent_pipe and gets stored in kernel buffer until the Child(execve) reads the data from it! Child/Scripts is stuck reading until the parent closes the write end of the parent_pipe
    }
    
    //Closing write end from parent pipe. Signals EOF to child reading from the pipe (fd_parent[0]/stdin)
    //POST: Body has already been sent // GET: 0 bytes read, just continiues
    close(fd_parent[1]);

    // 4. Always read stdout the same way
    std::string cgi_output = read_cgi_output(fd_child[0]);

    close(fd_child[0]);

    int	status = 0;
    waitpid(pid, &status, 0);


    /*
    Important: Always check WIFEXITED(status) before calling WEXITSTATUS(status). 
    WEXITSTATUS is only reliable if Pocess was not terminated by an unhandeled signal.
    If the process was terminated by an unhandled signal (such as a segfault or abort), 
    WEXITSTATUS returns garbage data.
    */

    if (WIFEXITED(status)) //true (non-zero) if Child ended normally (no unhandeled signal (e.g., SIGSEGV, SIGKILL))
    { 
        int exit_code = WEXITSTATUS(status);

        if (exit_code == 127){ // execve failed, reason not important
            return http_error_response(502);
        } 
        else if (exit_code != 0){ //Script Process crashed, exit code != 0
            return http_error_response(502);
    } 
    else if (WIFSIGNALED(status)) {
        // Child was killed by a signal (e.g., SIGSEGV, SIGKILL)
        int term_sig = WTERMSIG(status);+++
        std::cerr << "CGI process terminated by signal: " << term_sig << "\n";
    }

    return(cgi_to_http_response(cgi_output));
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