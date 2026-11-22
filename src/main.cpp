
#include "tempMono.hpp"
#include "Server.hpp"
#include "ConfigParser.hpp"

volatile __sig_atomic_t man_interrupt = false;

void signal_handler(int something)
{
	man_interrupt = true;
	(void)something;
}

int main(int argc, char* argv[])
{
	if (argc > 2){
		std::cerr << "Usage: " << argv[0] << " <config-file> or leave empty" << std::endl;
		return (1);
	}
	
	std::string configPath = "config/default.conf";
	if(argc == 2){
		configPath = argv[1];
	}

	// ── 1. Parse config file ──────────────────────────────────────────────
	ConfigParser config;
	try
	{
		config.parse(configPath);
	}
	catch (const ConfigParser::ConfigException& e)
	{
		std::cerr << "Config error: " << e.what() << std::endl;
		return (1);
	}
	// config.printConfig();
	if (config.getServers().empty())
	{
		std::cerr << "Config error: no server blocks found in " << argv[1] << std::endl;
		return (1);
	}

	signal(SIGINT, signal_handler);
	signal(SIGPIPE, SIG_IGN);   // writing to a closed CGI pipe / socket must not kill the server

	// ── 2. Build server socket from first server block ────────────────────
	// TODO: iterate all server blocks and create one Server per unique host:port.
	const ServerBlock& first = config.getServers()[0];

	sockaddr_in server_address;
	server_address.sin_family      = AF_INET;
	server_address.sin_port        = htons(static_cast<uint16_t>(first.port));
	server_address.sin_addr.s_addr = inet_addr(first.host.c_str());

	Server server(server_address, config);
	try
	{
		if (server.epollSetup() == false)
			return (1);
		if (server.createServer() == false)
			return (1);
		std::cout << "Server listening on "
		          << first.host << ":" << first.port << std::endl;
		for (size_t i = 1; i < config.getServers().size(); ++i)
		{
			const ServerBlock& srv = config.getServers()[i];
			if (!server.addListener(srv.host, srv.port))
				return (1);
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << '\n';
		return (1);
	}

	// ── 3. Event loop ─────────────────────────────────────────────────────
	bool server_status = true;
	while (server_status == true && man_interrupt == false)
	{
		server_status = server.epollLoop();
	}
	if (server_status == false)
		return (1);
	std::cout << "Server successfully shutting down." << std::endl;
	return (0);
}