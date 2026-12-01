<?php
// GET /api/download.php?id=123
// Streams the sample audio file to the plugin.

require_once __DIR__ . '/../includes/db.php';

$id = (int) ($_GET['id'] ?? 0);
if ($id <= 0) {
    http_response_code(400);
    echo 'Missing or invalid id';
    exit;
}

try {
    $db = getDB();
    $stmt = $db->prepare('SELECT filename, original_name, format FROM samples WHERE id = ?');
    $stmt->execute([$id]);
    $sample = $stmt->fetch();

    if (!$sample) {
        http_response_code(404);
        echo 'Sample not found';
        exit;
    }

    $filePath = UPLOAD_DIR . $sample['filename'];
    if (!file_exists($filePath)) {
        http_response_code(404);
        echo 'File not found on disk';
        exit;
    }

    $mime = match($sample['format']) {
        'wav', 'wave' => 'audio/wav',
        'mp3'         => 'audio/mpeg',
        default       => 'application/octet-stream'
    };

    header('Content-Type: ' . $mime);
    header('Content-Length: ' . filesize($filePath));
    header('Content-Disposition: attachment; filename="' . addslashes($sample['original_name']) . '"');
    header('Access-Control-Allow-Origin: *');
    header('Cache-Control: public, max-age=86400');

    readfile($filePath);
} catch (Exception $e) {
    http_response_code(500);
    echo 'Server error';
}
