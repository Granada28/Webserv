
/////////////////////////////////////////////////


#ifndef T_TEST_HPP
#define T_TEST_HPP


#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

# include <iostream>
# include <cstring>

# define CLIENT_BUFFER_SIZE 4096

//structs

struct HttpResponse{
  int statusCode;
  std::string statusMessage;
  std::map<std::string, std::string> headers;
  std::string body;
};

struct CgiResponse{
  int statusCode;
  std::string statusMessage;
  std::map<std::string, std::string> headers;
  std::string body;
};

struct Uri {
  std::string path;
  std::string raw;      //cgi-bin/echo.py?input=Hello+World
  std::string query;    //input=Hello+World
};

struct HttpRequest {
  std::string method;
  Uri uri;
  std::string version;

  std::map<std::string, std::string> headers;
  std::string body;
  size_t content_length;      //(J) brauche eventuell Noch Content Type Header
  std::string content_type;
  HttpRequest() : content_length(0) {}
};

struct LocationBlock {
    std::string path;                   // e.g. "/cgi-bin", "/uploads", "/"
    std::string root;                   // e.g. "/var/www/html"
    std::vector<std::string> methods;   // e.g. ["GET", "POST"]
    std::string index;                  // e.g. "index.html"
    bool autoindex;                     // true / false
    std::string cgiPath;                // e.g. "/usr/bin/python3" (empty if non-CGI)
    std::string redirect;               // return / rewrite directive if applicable
    size_t clientMaxBodySize;
};

// 2. Represents a single `server { ... }` block == 1 website and its filesstem
struct ServerBlock {
    int port;                               // e.g. 8080
    std::string host;                       // Listening Socket IP address for bind()
    std::vector<std::string> domains;       // DomainNames. The NGINX specification allows domains to take any number of space-separated arguments: e.g. ["localhost", "example.com"]. Storing them in a std::vector<std::string> ensures your parser can accept multiple names per line without syntax errors.
    std::map<int, std::string> errorPages;  // 404 -> "/errors/404.html"
    size_t clientMaxBodySize;
    std::string root;                   // Default root if location doesn't specify one

    std::vector<LocationBlock> locations; //stores individual location{} blocks of the server{} block
};

struct CgiState
{
    pid_t       pid;
    int         parent_out;     // Write end: send body to CGI stdin (-1 if closed/unused)
    int         parent_in;      // Read end: read output from CGI stdout (-1 if closed)
    
    std::string body_to_write;  // HTTP Request payload to be send to Script stdin if POST request
    size_t      bytes_written;  // Progress counter for non-blocking writes
    
    timespec    start_time;     // For enforcing CGI execution timeouts (504)
    bool        is_active;      // probably useless Quick flag to check if CGI is currently running

	// Resolved paths for execution (I test them while Routing when I check if it is a cgi request)
    std::string script_path;// = "/Users/Schule/Desktop/Webserv/Judith_CGI_Test/calc.py";
    std::string interpreter_path;// = "/usr/bin/python3";

    std::string raw_output;     // Raw data collected from CGI stdout
    CgiResponse cgi_response;
    CgiState() : pid(-1), parent_out(-1), parent_in(-1), bytes_written(0), is_active(false), script_path(""), interpreter_path(""){}
};

//dummy
class HttpParser {
  public:
    HttpParser() {}
    HttpParser(const HttpParser &src) { (void)src; }
    HttpParser &operator=(const HttpParser &src) { (void)src; return *this; }
    ~HttpParser() {}

    HttpRequest req_;
};

struct Client
{
	HttpParser		  	parser;
	int					      _client_fd;
	//bool				    keep_alive;
	// std::ifstream	_client_stream;
	
	char				    _buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	//ClientState		_state;
	//timespec			_last_activity;

	//Judith:
	CgiState            cgiState;
	HttpResponse        HttpResponse;
	const ServerBlock&	serverBlock; //setup while parsing HttpRequest

    Client(int fd, const ServerBlock& sb) 
        : _client_fd(fd), serverBlock(sb) 
    {
        _buffer[0] = '\0';
    }
};

/*Server Setup i need
class Server
{
	public:
		Server();
		Server(const sockaddr_in& config);
		~Server();
		//make copy (=) and copy assignment constructor(Server(Server))
		bool	createServer();
		bool	connectClient();
		bool	epollLoop();
		bool	epollSetup();
		int		acceptClient();
		void	handleClient(Client& cli);
		bool	respond(Client& cli, int fd);

		void new_client(int fd);//, Client& client
		void remove_client(int fd);
		void remove_all_clients();
		void check_and_rm_stale();

///// Judith Addition:

    // Fast timeout tracking with direct pointer access. For Pointers, use list, otherwise container issues when inserting, deleting: dangeling pointers!
    std::list<Client*> active_cgi_clients;
    
    // Could be a nice Idea: Fast routing table: maps ANY registered FD (socket or pipe) to its role and owner
    std::map<int, FdContext> fd_registry;

	private:
		int						_server_fd;
		int						_epoll_fd;
		sockaddr_in				_server_address;
		std::map<int, Client>	_client_map;
		epoll_event				_events[MAX_CLIENT_AMOUNT];
		timespec				_last_sweep;
}
*/


//mine

//Here starts my code

// File checking stuff basically still routing
bool                 checkextension(const std::string& path, const std::string& ext);
const LocationBlock* findMatchingLocation(const ServerBlock& server, const std::string& uriPath);
std::string          getroot(const LocationBlock& loc, const ServerBlock& srv);

class CgiHandler {
public:
  // Only public interface your server event loop needs to call
  static void runCGI(Client& cliient);
  static int  validateCgiFiles(Client& client);
  static bool isCgiRequest(const std::string& uri);

  // Public CGI Read-Write functions called if epoll triggers
  static bool readCgi(Client& cli);
  static void writeCgi(Client& cli);

private:
  CgiHandler(); //inhibit instantiation

  struct CgiResponse {
    int statusCode;
    std::string statusMessage;
    std::map<std::string, std::string> headers;
    std::string body;

    CgiResponse() : statusCode(0), statusMessage("") {}
  };

  // CGI Output parsing&validation. Need to be public because called from within readCGI
  static bool parseCgiOutput(Client& cli);
  static bool parseHeaderBlock(Client& cli, const std::string& HeaderBlock);
  static bool isValidStatus(Client& cli, const std::string& val);
  static bool isValidContentType(const std::string& ct);
  static bool isValidKey(const std::string& key);
  static bool isValidCgiOutput(std::string& cgi_output, CgiResponse& cgi_response);

  // CGI Request Validation
  static bool isValidLocation(const std::string& location);

  // CGI Child functions called from execCGI()
  static void         epollSetupCGI(Client& cli);
  static std::map<std::string, std::string> buildEnv(const HttpRequest& req, const Client& cli);
  static char**       buildArgv(const Client& cli);
  static char**       envMapToChar(const std::map<std::string, std::string>& envMap);
  static int          execCgi(Client& client);

  // CGI to HTTP
  static HttpResponse CgiToHttpResponse(const CgiResponse& cgi_response);
};





#endif


///////////////////////

