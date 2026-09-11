## **Executing programs vs executing scripts**\

"Program" and "script" describe how a language is designed to **run** at a fundamental level.\
The real distinction isn't whether a file can be compiled (since some scripts can be converted to binaries), but how it is intended to run by default.

>A **Program** is built to be a standalone, compiled, binary file that runs **directly** on the machines CPU .\
\
>A **Script** is built to be a plain-text file containing human-readable code. It is run **indirectly** through a interpreter.\
The interpreter (a separate compiled program like Python, Bash, or PHP) translates and runs its instructions line by line.\
Every time a HTTP Request runs a sc
```
Terminal
>> bash script.sh   //Run a Script with help of interpreter
```

> Exkurs Interpreter: A Interpreter is a software program whose job is is to convert source code to binary code **line by line**. A Interpreter never generates an executable. Most **Linux** distributions come with Python 3 pre-installed (/usr/bin/python3).


## 💡 Do WebServers run programs or scripts?
Short answer: Scripts

**Developers switched to scripts not to make servers safer, but to make their own lives easier.**
In the early web, almost everything was written in compiled languages like C. Doing that was slow, frustrating, and fragile. 
Scripts solved four massive headaches:
1. No compiling every time you change a line With C: 
Program: Edit -> recompile -> link -> restart -> test
Script: Edit file -> Refresh browser
2. No more memory bugs that crash the whole server
Script: An uncaught error throws an exceptiocleanly terminates a script with an error code without killing the process.
3. Simple deployments
Script: Gets interpreted from the Intepreter in the Server
Binary: Might not run on the Server even though it compiled on your machine
4. Security & Perfomrance Twist
Switching to scripts fixed nasty memory-corruption bugs (direct pointer arithmetic and raw memory access), but it created a new problem: because scripts are just text files, they dont need execution rights to be read by an interpreter. The Interpreter itself can be a security leak and makes the execution also less performant than running a compiled binary.\
Modern compiled languages (Go & Rust) offer the best of both worlds: they eliminate C's memory-safety hazards at compile time while retaining the speed, immutability, and isolation of standalone binaries.

### 💡 Remote Code Execution (RCE)
**When you serve web content, you must assume that any hosted file could be uploaded by an attacker.**

**Security Issues of Scripts:**
1. Scripts dont need -x rights, just -r. A script is just a text document. When an interpreter runs, it only needs read permission (+r) of the file to parse the text (python3 malicious.py)
2. The Interpreter runs the Script. Most architectural mismatches between Attacker and Server Machine can be overcome automatically.

💡 **Solution for RCE**
Never allow CGI to run on files in the uploads folder. Only run execve() if the request is inside an authorized CGI route (like /cgi-bin).\
If a request asks for a .py file in /uploads/, your server should either:
1. Treat it as a standard static file (open it with open(), read the text, send it back in the HTTP response body), or
2. Return a 403 Forbidden error.

**Security Advantage of Scripts**
**Why Extensive Attacks Often Fail When Limited Strictly to an Interpreter**
If an attacker is trapped inside an interpreter, they can cause serious damage to application data (stealing databases, wiping web files). But without compiling options, elevating their privileges to completely conquer the host operating system becomes dramatically harder.n This is why Compilers should never exist on public Servers.



### Compilers should never exist on public Servers
Allowing compilers like GCC or Clang on a live production server turns an ordinary security breach into a potential total host takeover and exposes your infrastructure to severe stability risks.
If an attacker can compile his code on the Server, it means zero Friction for the attack.
Compilers like GCC or Clang automatically link a malicious source code against your server's exact libraries and headers. The attack now hits with 100% precision whereas if the attacker tried to run a malious binary compiled on his computer, it might still be incompatible with the Servers System and the attack would fail.










\
\
\
\
\
\
--------

### NOTES TO BE DELETED



#### 1. Performance & Execution Speed
* **Instant Start Time:** Interpreters like Python read and execute text files immediately. Invoking a heavy system compiler (`gcc` or `clang`) on every incoming HTTP request takes hundreds of milliseconds and quickly exhausts host CPU and RAM.
* **No Server Downtime:** Updating application logic in a script file (`.py`) takes effect on the next HTTP request without needing to recompile code or restart the main web server binary.

#### 2. Sandboxed Memory Safety
* **Managed Runtimes:** Interpreters execute code inside a managed virtual environment. If a script contains a bug (e.g., an index out of bounds), the interpreter catches it as an exception and exits cleanly.
* **C Memory Risks:** Raw compiled C code runs directly on the hardware. Unchecked C code can perform illegal memory reads/writes, trigger `SIGSEGV` signals, or expose raw host process memory.

#### 3. Host System Security
* **No Compiler Injection:** Allowing on-the-fly C compilation exposes the server to compiler-flag injection attacks and heavy Denial-of-Service (DoS) vectors.
* **System Privilege Isolation:** Interpreters limit direct access to low-level kernel system calls (`syscall`), preventing malicious web scripts from escalating privileges or executing arbitrary machine code on the host OS.

> **Note for `webserv` CGI:** Regardless of whether CGI executes an interpreted script or a pre-compiled binary, our server uses `fork()` and `execve()` to ensure total process isolation. If a CGI program crashes, only the child process dies, leaving the main web server online.


### **Memory Access & System Privileges**\
**Interpreted Scripts (Python/PHP/Node):**\
Interpreters run code inside a managed runtime environment (a sandbox). A Python script cannot easily make direct, arbitrary raw memory writes or execute arbitrary assembly instructions. If a script tries to read outside an array, the interpreter catches an exception.

**Compiled C/C++ Binaries:**\



**exec** executes an executable

A compiled program is an executable binary file.

A script is usually a plain text file written to control, automate, or customize another software system (or the OS). It relies on a "host program" (the interpreter) to read and execute its instructions.

Web developers overwhelmingly favor scripting languages (Python, PHP, Node.js) for backend application logic.

If web logic were compiled into binary executables:

**A Script example**\
A .sh file containing Bash code is a plain text document containing instructions. It cannot execute on its own because the CPU cannot read text files.






### **Key Reasons Compilers Are Essential**

0. System-Level Control & Resource Constraints
Operating system kernels (Linux, macOS, Windows), device drivers, web browsers, video game graphics engines, and embedded microcontrollers (like standard car computers or medical devices) **must run on compiled languages** like C, C++, or Rust.\
They need **direct memory access**, precise hardware timing, and cannot tolerate the CPU and memory overhead of an interpreter.
1. Execution Speed (10x to 100x Faster)
Interpreters must analyze, translate, and check rules for every line of code while the program is actively running. If a loop runs 1,000,000 times, the interpreter re-evaluates those lines 1,000,000 times.
2. Advanced Hardware Optimization
During compilation, a compiler (like g++ or clang) restructures and optimizes your code to make it run as fast as humanly possible: