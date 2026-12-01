<?php
require_once __DIR__ . '/../includes/auth.php';
requireLogin();

$db = getDB();

if ($_SERVER['REQUEST_METHOD'] === 'POST' && !empty($_POST['delete_id'])) {
    $stmt = $db->prepare('SELECT filename FROM samples WHERE id = ?');
    $stmt->execute([$_POST['delete_id']]);
    $sample = $stmt->fetch();
    if ($sample) {
        $file = UPLOAD_DIR . $sample['filename'];
        if (file_exists($file)) unlink($file);
        $db->prepare('DELETE FROM samples WHERE id = ?')->execute([$_POST['delete_id']]);
        $success = 'Sample deleted.';
    }
}

$total = $db->query('SELECT COUNT(*) FROM samples')->fetchColumn();
$kicks = $db->query("SELECT COUNT(*) FROM samples WHERE category = 'Kicks'")->fetchColumn();
$snares = $db->query("SELECT COUNT(*) FROM samples WHERE category = 'Snares'")->fetchColumn();
$toms = $db->query("SELECT COUNT(*) FROM samples WHERE category = 'Toms'")->fetchColumn();

$catFilter = $_GET['category'] ?? '';
$search = trim($_GET['q'] ?? '');

$sql = 'SELECT s.*, u.username AS uploader FROM samples s LEFT JOIN users u ON s.uploaded_by = u.id WHERE 1=1';
$params = [];
if (in_array($catFilter, CATEGORIES)) {
    $sql .= ' AND s.category = ?';
    $params[] = $catFilter;
}
if ($search !== '') {
    $sql .= ' AND s.name LIKE ?';
    $params[] = "%$search%";
}
$sql .= ' ORDER BY s.created_at DESC';
$stmt = $db->prepare($sql);
$stmt->execute($params);
$samples = $stmt->fetchAll();

$pageTitle = 'Dashboard';
$activePage = 'dashboard';
require __DIR__ . '/../includes/header.php';
?>

<?php if (!empty($success)): ?>
    <div class="alert alert-success"><?= htmlspecialchars($success) ?></div>
<?php endif; ?>

<div class="stats">
    <div class="stat-card">
        <div class="stat-value"><?= $total ?></div>
        <div class="stat-label">Total Samples</div>
    </div>
    <div class="stat-card">
        <div class="stat-value" style="color:var(--orange)"><?= $kicks ?></div>
        <div class="stat-label">Kicks</div>
    </div>
    <div class="stat-card">
        <div class="stat-value"><?= $snares ?></div>
        <div class="stat-label">Snares</div>
    </div>
    <div class="stat-card">
        <div class="stat-value" style="color:#57a8e8"><?= $toms ?></div>
        <div class="stat-label">Toms</div>
    </div>
</div>

<div class="card">
    <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:16px;">
        <h2 class="card-title" style="margin-bottom:0;">Sample Library</h2>
        <a href="/admin/upload.php" class="btn btn-primary">+ Upload New</a>
    </div>

    <form method="GET" style="display:flex;gap:8px;margin-bottom:16px;">
        <select name="category" class="form-control" style="max-width:160px;" onchange="this.form.submit()">
            <option value="">All Categories</option>
            <?php foreach (CATEGORIES as $c): ?>
                <option value="<?= $c ?>" <?= $catFilter === $c ? 'selected' : '' ?>><?= $c ?></option>
            <?php endforeach; ?>
        </select>
        <input type="text" name="q" class="form-control" placeholder="Search..." value="<?= htmlspecialchars($search) ?>">
        <button type="submit" class="btn btn-orange btn-sm">Search</button>
    </form>

    <div class="table-wrap">
        <table>
            <thead>
                <tr><th>ID</th><th>Name</th><th>Category</th><th>Format</th><th>Size</th><th>Uploaded</th><th>Actions</th></tr>
            </thead>
            <tbody>
            <?php if (empty($samples)): ?>
                <tr><td colspan="7" style="text-align:center;color:var(--text-dim);padding:24px;">No samples found.</td></tr>
            <?php else: foreach ($samples as $s): ?>
                <tr>
                    <td><?= $s['id'] ?></td>
                    <td><strong><?= htmlspecialchars($s['name']) ?></strong></td>
                    <td><span class="badge badge-<?= strtolower($s['category']) ?>"><?= htmlspecialchars($s['category']) ?></span></td>
                    <td><?= strtoupper($s['format']) ?></td>
                    <td><?= number_format($s['file_size'] / 1024, 0) ?> KB</td>
                    <td><?= date('M j, Y', strtotime($s['created_at'])) ?></td>
                    <td>
                        <form method="POST" style="display:inline;" onsubmit="return confirm('Delete this sample?')">
                            <input type="hidden" name="delete_id" value="<?= $s['id'] ?>">
                            <button type="submit" class="btn btn-danger btn-sm">Delete</button>
                        </form>
                    </td>
                </tr>
            <?php endforeach; endif; ?>
            </tbody>
        </table>
    </div>
</div>

<?php require __DIR__ . '/../includes/footer.php'; ?>
