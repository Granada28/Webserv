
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
	const Config config = Config::setup_test();
	
	bool server_status = true;
	signal(SIGINT, signal_handler);

	// ── 4. Build server socket from first server block ───────────────────
	// TODO (Dev 2 — Networker): iterate all server blocks and create one
	//      Server instance per unique host:port combination.
	//      For now we use the first block only.
	const ServerBlock& first = servers[0];

	sockaddr_in server_address;
	server_address.sin_family      = AF_INET;
	server_address.sin_port        = htons(static_cast<uint16_t>(first.port));
	server_address.sin_addr.s_addr = inet_addr(first.host.c_str());

	Server server(server_address);
	server.config = config;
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

	// ── 5. Event loop ─────────────────────────────────────────────────────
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