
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
	const ConfigParser& config = ConfigParser::setup_test();
	
	bool server_status = true;
	signal(SIGINT, signal_handler);

	sockaddr_in	server_address;
	server_address.sin_family = AF_INET;
	server_address.sin_port = htons(TEST_PORT);
	server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);
	
	Server server(server_address, config);
	try
	{
		if (server.epollSetup() == false)
			return (1);
		if (server.createServer() == false)
			return (1);
		std::cout << "Server listening on "
		          << first.host << ":" << first.port << std::endl;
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