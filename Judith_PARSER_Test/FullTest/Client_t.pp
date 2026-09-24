#ifndef CLIENT_T_HPP
#define CLIENT_T_HPP

#include "valid.hpp"
#include "setup.hpp" //config file stuff for testing
#include "cgi_files/cgi.hpp" //cgi stuff for testing
//#include "cgi_t.hpp"

# define CLIENT_BUFFER_SIZE 4096
#include <sys/stat.h>

enum ClientState
{
	WAITING_FOR_REQUEST,
	CGI_WRITING,		// Waiting on parent_out to accept POST body
    CGI_READING,		// Waiting on parent_in to finish reading script output
	SENDING_RESPONSE,
	CONNECTION_CLOSED
};

//Judith:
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
  //CgiResponse cgi_response;
  CgiState() : pid(-1), parent_out(-1), parent_in(-1), bytes_written(0), is_active(false), script_path(""), interpreter_path(""){}
};

struct Client
{
	Client(int fd, int port, const Config& ConfigFile)
        : _client_fd(fd),
          _server_port(port),
          config(ConfigFile),
          keep_alive(true),
          serverBlock(NULL)			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
    {
        _buffer[0] = '\0';
    }

	
	HttpParser			parser;
	int					_client_fd;
	int                 _server_port; // stored at accept()
	bool				keep_alive;
	// std::ifstream		_client_stream;
	
	char				_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;

	//Judith:
	CgiState			cgiState;
	//HttpResponse		HttpResponse;
	const ServerBlock*	serverBlock; //setup while parsing HttpRequest
	const Config& config;



	bool virtual_hosting();
    bool get_target_path(const LocationBlock* loc);
	bool is_method_allowed(const LocationBlock* loc);
	void resolve_target(const LocationBlock* loc, const std::string& target_path);
	int	checkCgiRequest(const LocationBlock* loc);

	HttpParser			parser;
	int					_client_fd;
	int                 _server_port; // stored at accept()
	bool				keep_alive;
};

// class Client
// {
// 	public:
// 		// void*	get_buffer(){return(_buffer->data());};
// 		void*	get_buffer(){return(&_buffer);};
// 		HttpParser			parser;
// 		int					_client_fd;
// 		char				_buffer[CLIENT_BUFFER_SIZE];
// 		std::ifstream		_client_stream;
// 	private:
// 		// std::vector<char>	_buffer[CLIENT_BUFFER_SIZE];
// };

#endif