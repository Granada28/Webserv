/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Autoindex.hpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/05 22:18:58 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/08 21:49:08 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef AUTOINDEX_HPP
# define AUTOINDEX_HPP

#include <vector>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <sstream>
#include <algorithm>
#include "Client.hpp"
#include "tempMono.hpp"

struct DirEntry
{
    std::string name;   // raw filename from readdir
    bool        isDir;  // from stat()

    bool operator<(const DirEntry& other) const { return name < other.name; }
};

class Autoindex
{
    public:
        // Full chain: index -> autoindex listing -> 403.
        // Fills cli.response and registers EPOLLOUT, exactly like servestaticfile does.
        static bool autoindex_response(Client& cli, const LocationBlock* loc);

    private:
        Autoindex();    // never instantiated, static utility only

        static std::string make_http_line(std::string const& entryShown,
                                          std::string        dirName,
                                          std::string const& host,
                                          int                port);
        static bool         serialize_Autoindex(Client& cli,
                                                const std::vector<DirEntry>& entries);
        static bool         serve_index_file(Client& cli, const std::string& path);
};

#endif
// class Autoindex
// {
// 	public:
// 		bool autoindex_response(Client& cli);
// 	private:
// 		// virtual ~IAutoindex();
// 		bool serialize_Autoindex(Client& cli);
// 		std::string make_http_line(std::string const &dirEntry, std::string const &dirName, std::string const &host, int port);
// };

// #endif AUTOINDEX_HPP