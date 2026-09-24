
#include "Cgi.hpp"
#include "../Client.hpp"

int test_waitpid(const Client& cli){
    //// This part is only for running the Test, in Webserv, epollwait needs to monitor waiting

    int	status = 0;
    waitpid(cli.getCgiState().pid, &status, 0);
    /*
    Important: Always check WIFEXITED(status) before calling WEXITSTATUS(status). 
    WEXITSTATUS is only reliable if Pocess was not terminated by an unhandeled signal.
    If the process was terminated by an unhandled signal (such as a segfault or abort), 
    WEXITSTATUS returns garbage data.
    */

    if (WIFEXITED(status)) //true (non-zero) if Child ended normally (no unhandeled signal (e.g., SIGSEGV, SIGKILL))
    {
        int exit_code = WEXITSTATUS(status);
        std::cout << "Child ended normally. Exit_code " << exit_code << "\n";
        if (exit_code == 127){  // execve failed, reason not important
            return 127;         //http__errorresponse(502);
        } 
        else if (exit_code != 0){   //Script Process crashed, exit code != 0
            return exit_code;       //http__errorresponse(502);
        }
    }
    else if (WIFSIGNALED(status))
    {
        // Child was killed by a signal (e.g., SIGSEGV, SIGKILL)
        int term_sig = WTERMSIG(status);
        std::cerr << "CGI Child was killed by a signal (e.g., SIGSEGV, SIGKILL): " << term_sig << "\n";
        return term_sig;
    }
    return 0; //all good
}



//// ALIAS _ ROOT Config FILE

/*
1.
You have your CGI script located in a directory on your machine:
/var/www/my_scripts/
└── echo.py

2.
The Config File Written by an Evaluator
The evaluator wants any URL starting with /cgi-bin/ to run scripts inside /var/www/my_scripts/

location /cgi-bin/ {
    root /var/www/my_scripts;
    cgiPath /usr/bin/python3;
}

3.
A browser or curl requests:
GET /cgi-bin/echo.py HTTP/1.1
    - Configured Location.path: /cgi-bin/
    - Target URI: /cgi-bin/echo.py
    - Configured Location.Root: /var/www/my_scripts

    if root was named alias; you can start a logic that takes away "/cgi-bin/" from /cgi-bin/echo.py



The 3 Options You Have
Option A: Pure Nginx Compliance (No alias)

    Keep strict Nginx root behavior: path = root + uri.

    Catch: You must supply your own test config files during evaluation and explain to your peers: "Our server follows strict RFC and Nginx standards, where root appends the URI. If you want /cgi-bin/test.py, the filesystem must match root/cgi-bin/test.py."

    This is 100% compliant with the subject, but requires you to defend it against confused peers.

Option B: Support both root and alias (Cleanest)

    Keep root doing standard concatenation (root + uri).

    Add a simple alias directive that does replacement (alias + (uri - location)).

    Takes about 10 lines of parsing code, eliminates ambiguity, and gives you bonus credibility for understanding Nginx internals.

    std::string resolvePath(const LocationBlock& loc, const ServerBlock& srv, const std::string& uriPath) {
    // 1. If alias is defined, REPLACE the location prefix
    if (!loc.alias.empty()) {
        std::string relativePath = uriPath.substr(loc.path.length()); 
        return loc.alias + relativePath;
    }

    // 2. Otherwise fall back to root (APPEND the full URI)
    std::string root = !loc.root.empty() ? loc.root : srv.root;
    return root + uriPath;
}

Option C: Make root "Smart" (The Pragmatic 42 Way)
    -Only support root, but detect if the location prefix is already included at the end of the root path:
    // If root already ends with "/cgi-bin", don't append "/cgi-bin" twice
    if (loc.root.length() >= loc.path.length() &&
        loc.root.substr(loc.root.length() - loc.path.length()) == loc.path) {
        return loc.root + uriPath.substr(loc.path.length());
    }
    return loc.root + uriPath;
*/