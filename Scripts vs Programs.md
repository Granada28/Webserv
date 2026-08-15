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
\
> Exkurs Interpreter: A Interpreter is a software program whose job is is to convert source code to binary code **line by line**. A Interpreter never generates an executable. Most **Linux** distributions come with Python 3 pre-installed (/usr/bin/python3).


## Do Webservers run programs or scripts?
Short answer: NO programs, for security and performance reasons.

### **When you serve web content, you must assume that any hosted file could eventually be manipulated, uploaded, or edited by an attacker.**
Webservers typically **DO NOT** compile files into machine code (assembly) or run executables (.cgi, .exe, .dll, .com, .elf, .bin) directly via exec().\
Because allowing to use system compilers like gcc or clang could give direct access to the process's memory and even the OS kernel (syscall()) or the Host machine.\             
If your web server compiles and executes a .c file hosted on its filesystem, it could have direct 
A malicious .c file can use buffer overflows or memory corruption to corrupt surrounding memory, execute shellcode, or attempt privilege escalation attacks on the host OS.\
This introduces critical vulnerabilities:
- **Compiler Flag Injection:** trick the server into linking against malicious system libraries or executing unintended shell commands.
- **Denial of Service (DoS) via Resource Exhaustion:** Compiling code is extremely CPU- and memory-intensive. An attacker sending 1,000 requests to test.c maxes out CPU.
- **Arbitrary Native Code Execution:** If there is a File Upload Vulnerabilty, an attacker can upload, compile and run a program on your machine!
\
### **Why running a script is safer and faster**
Running a script line-by-line starts working immediately, whereas compiling requires the computer to read, analyze, and build the entire program before it can execute a single line.
Because the interpreter starts instantly and produces output line-by-line, the web server can stream that output straight to your browser using Transfer-Encoding: chunked
Interpreters like Python read and execute text files immediately.

Production web servers and standard CGI workflows use interpreted scripts (like Python, PHP, or Bash) or pre-compiled binaries for several critical reasons:

### **How Real Projects Mix Compiled and Interpreted Languages**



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