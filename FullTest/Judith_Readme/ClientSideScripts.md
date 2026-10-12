
**Client-side** and **Server-side** Scripts differ primarily in\

  **1. Where the execution occurs**\
  **2. What resources the code can access**


**What a browser does with a script while parsing the HTML is completely separate from what your web server does with a script:**

>**Client Side Scripts**

Client-side scripts
 - written directly inside an HTML file with `<script>` tags 
 - or imported from external .js files
get are downloaded from the Server by the browser and are **executed locally** inside the Browser on your machine, when loading or interacting with the page.\
When the browser encounters a `<script>` tag, it halts HTML parsing, downloads the .js file, executes it (**parser blocking**),\
and only then continues parsing the remaining HTML.\
To prevent scripts from freezing the page download and parsing, devveopers use two main attributes: \<script async\> and \<script defer\>.
**Executing a JavaScript**  means loading it (like "compiling") into the Browsers Ram memory, so that it is ready to use, once the page has loaded.\ 
When user interacts with the page, the JavaScript (most common) functions get triggered.\

The Webserver sends the actual raw source code files over the network to the user's browser. That is why:
**Anyone accessing the website has complete access to view, download, copy, and modify the Scripts source code using standard browser tools like DevTools (F12), "View Page Source", or network inspectors.**


**Client Side Script Examples:**
  - Checking password strength
  - verifying email formatting
  - Changing to Dark Theme
  - DropDown Menu
  - Liking A Post, Loading more Comments
  - Saving user preferences locally on their device
  - Handling drag-and-drop file uploads Interface

---