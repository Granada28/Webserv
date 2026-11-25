#include "Cgi.hpp"
#include "Server.hpp"

/*
 * Writes the HTTP request body to the CGI child process via the parent output
 * pipe. This function is called when the client sends a POST request with a
 * body. This function gets called from the epoll event loop when the parent
 * pipe is ready for writing (EPOLLOUT). This function closes fd if body is
 * fully written.
 */
void Server::writeCgi(Client &cli) {
	const std::string &body = cli.parser.request.body;

	if (cli.cgi.cgi_stdin == -1)
		return;

	size_t left = body.size() - cli.cgi.total_bytes_written;
	size_t chunk = (left < 1048576) ? left : 1048576;

	ssize_t n = write(cli.cgi.cgi_stdin, body.c_str() + cli.cgi.total_bytes_written, chunk);
	
	if (n > 0) {
		cli._last_activity.tv_sec = timestamp().tv_sec;
		cli.cgi.total_bytes_written += static_cast<size_t>(n);
	} 
	else {
		//do not abort the CGI if write() to cgi_stdin fails. The script might handle this or reject the input itself
		cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);
		std::string().swap(cli.parser.request.body);
		return;
	}
	
	if (cli.cgi.total_bytes_written >= body.size()) {
		cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);
		std::string().swap(cli.parser.request.body);
	}

}



// // Right now we are inside YoupiBanane or www/cgi-bin. We need to adjust ./cgi_tester to be ../ or ../../cgi_tester
static std::string adjustInterpreterPath(const std::string &dir, std::string interp) {

	// Any path starting with / is an absolute path
	if (interp.empty() || interp[0] == '/')
		return interp;

	std::string prefix;
	size_t pos = 0;

	while (pos < dir.size()) {
	size_t start = dir.find_first_not_of('/', pos);
	if (start == std::string::npos)
	  break;

	size_t end = dir.find('/', start);
	size_t len = (end == std::string::npos) ? std::string::npos : end - start;
	std::string segment = dir.substr(start, len);

	if (segment != ".")
	  prefix += "../";

	pos = (end == std::string::npos) ? dir.size() : end;
	}

	if (interp.compare(0, 2, "./") == 0)
	interp.erase(0, 2);
	return prefix + interp;
}

// this is needed because cgi_pass could be a relative path (realitive to loc) like ./cgi_tester
static void prepareChildDir(CgiProcess &cgi) {
	size_t slash = cgi.script_path.find_last_of('/');
	if (slash == std::string::npos)
	return;

	// split at last '/'
	std::string dir = cgi.script_path.substr(0, slash);		//"./www/cgi-bin"
	std::string base = cgi.script_path.substr(slash + 1);	//"hello.py"

	if (dir.empty() || chdir(dir.c_str()) != 0)				//moves the child process into www/cgi-bin/ (The OS now records that this process is standing inside www/cgi-bin/.)
		return;

	cgi.interpreter_path = adjustInterpreterPath(dir, cgi.interpreter_path);	//Because "/usr/bin/python3" starts with /, adjustInterpreterPath
	// Update script path & env to "hello.py"
	cgi.script_path = base;
	cgi.env["SCRIPT_FILENAME"] = base;

	// Execute: execve("/usr/bin/python3", {"/usr/bin/python3", "hello.py", NULL}, env)
}

// Setup pipes, execute child process, store CGI pipe fds inside CgiProcess
// struct, return. Pipes are uni-directional: either child or parent writes to
// each end.
bool CgiHandler::execCgi(CgiProcess &cgi,
                         const std::vector<int> &fds_to_close) {
  int parent_to_child[2];
  if (pipe(parent_to_child) < 0) {
    std::cerr << "[ERROR] Failed to create pipe for CGI stdin." << std::endl;
    return false;
  }

  int child_to_parent[2];
  if (pipe(child_to_parent) < 0) {
    std::cerr << "[ERROR] Failed to create pipe for CGI stdout." << std::endl;
    close(parent_to_child[0]);
    close(parent_to_child[1]);
    return false;
  }

  if (!set_nonblocking(parent_to_child[1]) ||
      !set_nonblocking(child_to_parent[0])) {
    std::cerr << "[ERROR] Failed to set CGI pipes to non-blocking mode."
              << std::endl;
    close(parent_to_child[0]);
    close(parent_to_child[1]);
    close(child_to_parent[0]);
    close(child_to_parent[1]);
    return false;
  }

  std::cout.flush();
  std::cerr.flush();
  pid_t pid = fork();
  if (pid < 0) {
    std::cerr << "[ERROR] Failed to fork CGI process." << std::endl;
    close(parent_to_child[0]);
    close(parent_to_child[1]);
    close(child_to_parent[0]);
    close(child_to_parent[1]);
    return false;
  }

  if (pid == 0) {
    dup2(child_to_parent[1], STDOUT_FILENO);
    dup2(parent_to_child[0], STDIN_FILENO);

    close(child_to_parent[1]);
    close(parent_to_child[0]);
    close(child_to_parent[0]);
    close(parent_to_child[1]);

    // Don't leak the server's sockets / epoll fd / other CGI pipes into the
    // script: a CGI holding a client socket would keep that connection open.
    for (size_t i = 0; i < fds_to_close.size(); ++i) {
      if (fds_to_close[i] > STDERR_FILENO)
        close(fds_to_close[i]);
    }

	prepareChildDir(cgi);

    char **env = CgiHandler::envMapToChar(cgi.env);
    char **argv = CgiHandler::buildArgv(cgi);

    const char *binaryToExec = cgi.interpreter_path.empty()
                                   ? cgi.script_path.c_str()
                                   : cgi.interpreter_path.c_str();

    execve(binaryToExec, argv, env);
    std::exit(127);
  }

  close(parent_to_child[0]);
  close(child_to_parent[1]);

  cgi.cgi_stdout = child_to_parent[0];
  cgi.cgi_stdin = parent_to_child[1];
  cgi.pid = pid;

  return true;
}

// Start CGI execution. Register child STDOUT to epoll so Server can read CGI
// output. If POST: register child STDIN to epoll too so writing to stdin and
// reading from stdout happen simultaneously.
void Server::serve_Cgi(Client& cli)
{
    cli.buildEnvMap();

    std::vector<int> fds_to_close;
    if (_epoll_fd > STDERR_FILENO)
        fds_to_close.push_back(_epoll_fd);
    for (std::map<int, int>::const_iterator it = _listen_ports.begin(); it != _listen_ports.end(); ++it)
        fds_to_close.push_back(it->first);
    for (std::map<int, Client *>::const_iterator it = _client_map.begin(); it != _client_map.end(); ++it)
        fds_to_close.push_back(it->first);
    for (std::map<int, int>::const_iterator it = _cgi_map.begin(); it != _cgi_map.end(); ++it)
        fds_to_close.push_back(it->first);

    if (!CgiHandler::execCgi(cli.cgi, fds_to_close))
    {
        std::cout << "[ERROR] Failed setup and execute CGI script: " << cli.cgi.script_path
                  << std::endl;
        cli.sendErrorResponse(500);
        return;
    }

    cli.mute_socket();
    cli.cgi.state = CGI_RUNNING;
    cli._last_activity = timestamp();

    if (!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdout, EPOLLIN))
    {
        std::cout << "[ERROR] Failed to add CGI stdout to epoll for reading: "
                  << cli.cgi.script_path << std::endl;
        cli.cgiFail(500, _cgi_map);
        return;
    }
    // std::cout << "[DEBUG] Added CGI stdout to epoll" << std::endl;

    if (cli.parser.request.method == "GET")
    {
        // std::cout << "[DEBUG] GET request, closing CGI stdin pipe" << std::endl;
        Server::closeFd(cli.cgi.cgi_stdin);
    }
    else if (cli.parser.request.method == "POST")
    {
        const std::string& body = cli.parser.request.body;
        if (body.empty())
        {
            // std::cout << "[DEBUG] POST request with empty body, closing CGI stdin
            // pipe" << std::endl;
            Server::closeFd(cli.cgi.cgi_stdin);
            return;
        }
        cli.cgi.total_bytes_written = 0;
        if (!cgiAddToEpoll(cli._client_fd, cli.cgi.cgi_stdin, EPOLLOUT))
        {
            std::cout << "[ERROR] Failed to add CGI stdin to epoll for writing: "
                      << cli.cgi.script_path << std::endl;
            cli.cgiFail(500, _cgi_map);
            return;
        }
        // std::cout << "[DEBUG] CGI POST request: Added CGI stdin to epoll" <<
        // std::endl;
    }
    // std::cout << "[DEBUG] CGI process started with PID: " << cli.cgi.pid <<
    // std::endl;
}
