<?php
define('DB_HOST', 'localhost');
define('DB_NAME', 'btrigger');
define('DB_USER', 'root');
define('DB_PASS', '');

define('UPLOAD_DIR', __DIR__ . '/uploads/');
define('MAX_FILE_SIZE', 50 * 1024 * 1024);
define('ALLOWED_EXTENSIONS', ['wav', 'wave', 'mp3', 'tci']);
define('CATEGORIES', ['Kicks', 'Snares', 'Toms']);

define('SITE_NAME', 'B Trigger');
define('SITE_URL', 'https://trigger.bartists.info');

session_start();
