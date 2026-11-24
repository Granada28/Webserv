<?php
header("Content-Type: text/plain; charset=utf-8");

echo "Hello World from PHP CGI!\n";
echo "PHP Version: " . phpversion() . "\n";
echo "Method: " . ($_SERVER["REQUEST_METHOD"] ?? "GET") . "\n";

$query = $_SERVER["QUERY_STRING"] ?? "";
if ($query !== "") {
    echo "Query: " . $query . "\n";
}

$body = file_get_contents("php://input");
if ($body !== false && $body !== "") {
    echo "Body: " . $body . "\n";
}
?>
