/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Autoindex.hpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/05 22:18:58 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/08 21:54:10 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef AUTOINDEX_HPP
#define AUTOINDEX_HPP

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "Client.hpp"
#include "Webserv.hpp"

struct DirEntry
{
    std::string name;
    bool        isDir;

    bool operator<(const DirEntry& other) const { return name < other.name; }
};

class Autoindex
{
public:
    // Full chain: index -> autoindex listing -> 403.
    // Fills cli.response and registers EPOLLOUT, exactly like servestaticfile does.
    static bool autoindex_response(Client& cli, const LocationBlock* loc);

private:
    // Static-only utility: not instantiable / copyable (declared, not defined)
    Autoindex();
    Autoindex(const Autoindex& other);
    Autoindex& operator=(const Autoindex& other);
    ~Autoindex();

    static std::string make_http_line(const std::string& entryShown, std::string dirName,
                                      const std::string& host, int port);
    static bool        serialize_Autoindex(Client& cli, const std::vector<DirEntry>& entries);
    static bool        serve_index_file(Client& cli, const std::string& path);
};

#endif
