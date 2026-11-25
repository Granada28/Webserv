#include "ConfigParser.hpp"
#include "Server.hpp"
#include "Webserv.hpp"

volatile sig_atomic_t man_interrupt = false;

void signal_handler(int something)
{
    man_interrupt = true;
    (void)something;
}

static std::string effectiveBindHost(const std::vector<ServerBlock>& servers,
                                     const ServerBlock& target)
{
    for (size_t i = 0; i < servers.size(); ++i)
    {
        if (servers[i].port == target.port && servers[i].host == "0.0.0.0")
            return "0.0.0.0";
    }
    return target.host;
}

int main(int argc, char* argv[])
{
    if (argc > 2)
    {
        std::cerr << "Usage: " << argv[0] << " <config-file> or leave empty" << std::endl;
        return 1;
    }

    std::string configPath = "config/default.conf";
    if (argc == 2)
        configPath = argv[1];

    ConfigParser config;
    try
    {
        config.parse(configPath);
    }
    catch (const ConfigParser::ConfigException& e)
    {
        std::cerr << "Config error: " << e.what() << std::endl;
        return 1;
    }

    if (config.getServers().empty())
    {
        std::cerr << "Config error: no server blocks found in " << configPath << std::endl;
        return 1;
    }

    signal(SIGINT, signal_handler);
    signal(SIGPIPE, SIG_IGN);

    const ServerBlock& first = config.getServers()[0];
    std::string firstHost = effectiveBindHost(config.getServers(), first);

    sockaddr_in server_address;
    std::memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family      = AF_INET;
    server_address.sin_port        = htons(static_cast<uint16_t>(first.port));
    server_address.sin_addr.s_addr = ipv4ToNetworkOrder(firstHost);

    Server server(server_address, config);
    try
    {
        if (!server.epollSetup())
            return 1;
        if (!server.createServer())
            return 1;
        std::cout << "Server listening on "
                  << firstHost << ":" << first.port << std::endl;
        for (size_t i = 1; i < config.getServers().size(); ++i)
        {
            const ServerBlock& srv = config.getServers()[i];
            std::string bindHost = effectiveBindHost(config.getServers(), srv);
            if (!server.addListener(bindHost, srv.port))
                return 1;
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }

    bool server_status = true;
    while (server_status && !man_interrupt)
        server_status = server.epollLoop();
    if (!server_status)
        return 1;
    std::cout << "Server successfully shutting down." << std::endl;
    return 0;
}
