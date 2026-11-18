/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Autoindex.cpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/05 22:44:00 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/08 21:48:45 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Autoindex.hpp"



/* ------------------------- file-local helpers ------------------------- */

static std::string sizeToString(size_t n)
{
    std::ostringstream ss;
    ss << n;
    return ss.str();
}

// Percent-encode for use inside href. '/' is kept on purpose (dirName + "dir/").
static std::string percentEncode(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(s[i]);
        bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                    c == '.' || c == '~' || c == '/';
        if (safe)
            out += static_cast<char>(c);
        else
        {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

// Escape for visible text on the page (XSS-safe filenames like "<script>.txt").
static std::string htmlEscape(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        switch (s[i])
        {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            default:   out += s[i];
        }
    }
    return out;
}

// dir + "/" + name with exactly one slash
static std::string joinPath(const std::string& dir, const std::string& name)
{
    if (!dir.empty() && dir[dir.size() - 1] == '/')
        return dir + name;
    return dir + "/" + name;
}

/* ------------------------------ Autoindex ------------------------------ */

bool Autoindex::serve_index_file(Client& cli, const std::string& path)
{
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
    {
        cli.sendErrorResponse(404);
        return false;
    }
    std::ifstream file(path.c_str(), std::ios::in | std::ios::binary);
    if (!file.is_open())
    {
        cli.sendErrorResponse(403);
        return false;
    }

    cli.response.reset();
    cli.response.statusCode    = "200";
    cli.response.statusMessage = "OK";
    cli.response.body.resize(static_cast<size_t>(st.st_size));
    if (st.st_size > 0)
        file.read(&cli.response.body[0], static_cast<std::streamsize>(st.st_size));
    file.close();

    // index files are html in practice; share getmimetype() via a header once it's not static anymore
    cli.response.headers["Content-Type"]   = "text/html";
    cli.response.headers["Content-Length"] = sizeToString(cli.response.body.size());
    cli.response.headers["Connection"]     = cli.keep_alive ? "keep-alive" : "close";
    cli.applySessionCookies(path);
    cli.response.serialize();
    cli.registerEpoll(EPOLLOUT);
    return true;
}

bool Autoindex::autoindex_response(Client& cli, const LocationBlock* loc)
{
    const std::string dirPath = cli.targetPath();
    const std::string uriPath = cli.getParser().request.path;

    /* 1. index always wins — stat the candidate directly, never scan */
    if (loc != NULL && !loc->index.empty())
    {
        const std::string indexPath = joinPath(dirPath, loc->index);
        struct stat st;
        if (stat(indexPath.c_str(), &st) == 0 && S_ISREG(st.st_mode))
            return serve_index_file(cli, indexPath);
    }

    /* 2. no index found: if index was configured, 404; if autoindex off -> 403 */
    if (loc == NULL || !loc->autoindex)
    {
        if (loc != NULL && !loc->index.empty())
            cli.sendErrorResponse(404);
        else
            cli.sendErrorResponse(403);
        return false;
    }

    /* 3. collect directory entries */
    DIR* dir = opendir(dirPath.c_str());
    if (dir == NULL)
    {
        cli.sendErrorResponse(errno == EACCES ? 403 : 500);
        return false;
    }

    std::vector<DirEntry> entries;
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL)
    {
        const std::string name = entry->d_name;   // copy out NOW — next readdir() overwrites this
        if (name == "." || name == "..")
            continue;

        DirEntry e;
        e.name  = name;
        e.isDir = false;
        struct stat st;                             // fields only valid if stat() succeeds
        if (stat(joinPath(dirPath, name).c_str(), &st) == 0)
            e.isDir = S_ISDIR(st.st_mode);
        entries.push_back(e);
    }
    closedir(dir);                                  // exactly once, always reached

    std::sort(entries.begin(), entries.end());      // readdir order is arbitrary

    /* 4. build the page and the response */
    return serialize_Autoindex(cli, entries);
}

bool Autoindex::serialize_Autoindex(Client& cli, const std::vector<DirEntry>& entries)
{
    const std::string dirName = cli.getParser().request.path;   // URI, e.g. "/files/"
    const std::string host    = cli.getParser().validHostname();  // Host header, port stripped
    const int         port    = cli.getServerPort();

    std::ostringstream body;
    body << "<!DOCTYPE html>\r\n<html>\r\n<head>\r\n"
         << "\t<meta charset=\"utf-8\">\r\n"
         << "\t<title>Index of " << htmlEscape(dirName) << "</title>\r\n"
         << "</head>\r\n<body>\r\n"
         << "\t<h1>Index of " << htmlEscape(dirName) << "</h1>\r\n";

    // parent-directory link when not at root
    if (!dirName.empty() && dirName != "/")
    {
        std::string parent = dirName;
        if (!parent.empty() && parent[parent.size() - 1] == '/')
            parent.erase(parent.size() - 1);
        size_t pos = parent.find_last_of('/');
        parent = (pos == std::string::npos) ? "/" : parent.substr(0, pos + 1);
        body << "\t\t<p><a href=\"http://" << host << ":" << port
             << percentEncode(parent) << "\">../</a></p>\n";
    }

    for (size_t i = 0; i < entries.size(); ++i)
    {
        const std::string shown = entries[i].name + (entries[i].isDir ? "/" : "");
        body << make_http_line(shown, dirName, host, port);
    }

    body << "\t<hr>\r\n\t<p><i>webserv</i></p>\r\n</body>\r\n</html>\r\n";

    cli.response.reset();
    cli.response.body          = body.str();
    cli.response.statusCode    = "200";
    cli.response.statusMessage = "OK";
    cli.response.headers["Content-Type"]   = "text/html";
    cli.response.headers["Content-Length"] = sizeToString(cli.response.body.size());
    cli.response.headers["Connection"]     = cli.keep_alive ? "keep-alive" : "close";
    cli.response.serialize();      // builds rawresponse, sets isready — then handleClientWrite drains it
    cli.registerEpoll(EPOLLOUT);
    return true;
}

// entryShown: raw name plus '/' for dirs ("mydir/", "file.txt"); dirName: request URI
std::string Autoindex::make_http_line(std::string const& entryShown, std::string dirName,
                                      std::string const& host, int port)
{
    if (dirName.empty())
        dirName = "/";
    if (dirName[dirName.size() - 1] != '/')
        dirName += '/';

    std::stringstream stream;
    stream << "\t\t<p><a href=\"http://" << host << ":" << port
           << percentEncode(dirName) << percentEncode(entryShown)
           << "\">" << htmlEscape(entryShown) << "</a></p>\n";
    return stream.str();
}

// bool Autoindex::autoindex_response(Client& cli)
// {
	// struct dirent* entry;
	// std::vector<struct dirent> entries;
// 
	// DIR* dir = opendir(cli.targetPath().c_str());
	// if (dir == NULL)
		// return (false);
	// while ((entry = readdir(dir)) != NULL)
	// {
		// entries.push_back(*entry);
	// }
	// get contents of directory, look for index, 
	// if ()//if index exists
	// {
		// serve the index file
	// }
	// else if ()//if index does not eixst and autoindex is on make autoindex page
	// {
		// make the autoindex
	// }
	// else//send error that autindex isnt allowed
	// {
		// 
	// }
	// DIR directory;
// }
// 
// bool Autoindex::serialize_Autoindex(Client& cli)
// {
	// input variable directory contents
	// make start of http file
	// while loop through the make http line
	// end http file
// }
// 
// std::string Autoindex::make_http_line(std::string const &dirEntry, std::string const &dirName, std::string const &host, int port)
// {
	// std::stringstream stream;
	// stream << "\t\t<p><a href=\"http://" + host + ":" << port << dirName + "/" + dirEntry + "\">" + dirEntry + "</a></p>\n";
	// return (stream.str());
// }