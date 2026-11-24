<?php
$visits = isset($_COOKIE["php_visits"]) ? ((int)$_COOKIE["php_visits"] + 1) : 1;
setcookie("php_visits", (string)$visits, time() + 3600, "/");
header("Content-Type: text/plain; charset=utf-8");

echo "PHP CGI Cookie Demo\n";
echo "php_visits: " . $visits . "\n";
if (!empty($_COOKIE)) {
    echo "Incoming Cookies:\n";
    foreach ($_COOKIE as $k => $v) {
        echo "  " . $k . " = " . $v . "\n";
    }
}
?>
