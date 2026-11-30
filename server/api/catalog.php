<?php
// GET /api/catalog.php
// Returns sample catalog as JSON grouped by category.
// The B Trigger plugin fetches this to populate its Factory tree.

header('Content-Type: application/json');
header('Access-Control-Allow-Origin: *');
header('Cache-Control: public, max-age=300');

require_once __DIR__ . '/../includes/db.php';

try {
    $db = getDB();
    $stmt = $db->query('SELECT id, name, category, file_size AS size, format FROM samples ORDER BY category, name');
    $rows = $stmt->fetchAll();

    $catalog = ['Kicks' => [], 'Snares' => [], 'Toms' => []];
    foreach ($rows as $r) {
        $cat = $r['category'];
        if (!isset($catalog[$cat])) $catalog[$cat] = [];
        $catalog[$cat][] = [
            'id'     => (int) $r['id'],
            'name'   => $r['name'],
            'size'   => (int) $r['size'],
            'format' => $r['format']
        ];
    }

    echo json_encode($catalog, JSON_PRETTY_PRINT | JSON_UNESCAPED_UNICODE);
} catch (Exception $e) {
    http_response_code(500);
    echo json_encode(['error' => 'Server error']);
}
