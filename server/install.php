<?php
// Run once to set up the database tables and default admin user.
// php install.php   OR   visit /install.php in browser
// DELETE THIS FILE AFTER SETUP!

require_once __DIR__ . '/config.php';

$pdo = new PDO(
    'mysql:host=' . DB_HOST . ';charset=utf8mb4',
    DB_USER, DB_PASS,
    [PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION]
);

$pdo->exec('CREATE DATABASE IF NOT EXISTS `' . DB_NAME . '` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci');
$pdo->exec('USE `' . DB_NAME . '`');

$pdo->exec("
CREATE TABLE IF NOT EXISTS users (
    id INT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(64) NOT NULL UNIQUE,
    password VARCHAR(255) NOT NULL,
    display_name VARCHAR(128) DEFAULT '',
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    updated_at DATETIME DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB
");

$pdo->exec("
CREATE TABLE IF NOT EXISTS samples (
    id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(255) NOT NULL,
    category ENUM('Kicks','Snares','Toms') NOT NULL,
    filename VARCHAR(255) NOT NULL,
    original_name VARCHAR(255) NOT NULL,
    file_size BIGINT NOT NULL DEFAULT 0,
    format VARCHAR(16) NOT NULL DEFAULT 'wav',
    uploaded_by INT,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (uploaded_by) REFERENCES users(id) ON DELETE SET NULL
) ENGINE=InnoDB
");

$hash = password_hash('admin123', PASSWORD_BCRYPT);
$stmt = $pdo->prepare("INSERT IGNORE INTO users (username, password, display_name) VALUES (?, ?, ?)");
$stmt->execute(['admin', $hash, 'Administrator']);

$out = "Database setup complete.\n"
     . "Default admin: admin / admin123\n"
     . "IMPORTANT: Change the default password after first login!\n"
     . "IMPORTANT: Delete install.php from production!\n";

if (php_sapi_name() === 'cli') {
    echo $out;
} else {
    echo '<pre>' . htmlspecialchars($out) . '</pre>';
}
