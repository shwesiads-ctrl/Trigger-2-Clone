<?php
require_once __DIR__ . '/../includes/auth.php';
requireLogin();

$error = '';
$success = '';

if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $category = $_POST['category'] ?? '';
    $customName = trim($_POST['name'] ?? '');

    if (!in_array($category, CATEGORIES)) {
        $error = 'Please select a valid category.';
    } elseif (empty($_FILES['audio']) || $_FILES['audio']['error'] !== UPLOAD_ERR_OK) {
        $error = 'Upload failed. Please select a file.';
    } else {
        $file = $_FILES['audio'];
        $ext = strtolower(pathinfo($file['name'], PATHINFO_EXTENSION));

        if (!in_array($ext, ALLOWED_EXTENSIONS)) {
            $error = 'Unsupported file type. Allowed: ' . implode(', ', ALLOWED_EXTENSIONS);
        } elseif ($file['size'] > MAX_FILE_SIZE) {
            $error = 'File too large. Maximum: ' . (MAX_FILE_SIZE / 1024 / 1024) . ' MB.';
        } else {
            $uuid = bin2hex(random_bytes(16));
            $storedName = $category . '/' . $uuid . '.' . $ext;
            $destPath = UPLOAD_DIR . $storedName;
            $displayName = $customName !== '' ? $customName : pathinfo($file['name'], PATHINFO_FILENAME);

            if (move_uploaded_file($file['tmp_name'], $destPath)) {
                $db = getDB();
                $stmt = $db->prepare('INSERT INTO samples (name, category, filename, original_name, file_size, format, uploaded_by) VALUES (?, ?, ?, ?, ?, ?, ?)');
                $stmt->execute([$displayName, $category, $storedName, $file['name'], $file['size'], $ext, $_SESSION['user_id']]);
                $success = 'Uploaded: ' . htmlspecialchars($displayName);
            } else {
                $error = 'Failed to save file.';
            }
        }
    }
}

$pageTitle = 'Upload';
$activePage = 'upload';
require __DIR__ . '/../includes/header.php';
?>

<div class="card">
    <h2 class="card-title">Upload Sample</h2>

    <?php if ($error): ?><div class="alert alert-error"><?= $error ?></div><?php endif; ?>
    <?php if ($success): ?><div class="alert alert-success"><?= $success ?></div><?php endif; ?>

    <form method="POST" enctype="multipart/form-data">
        <div class="form-group">
            <label for="category">Category</label>
            <select name="category" id="category" class="form-control" required>
                <option value="">-- Select Category --</option>
                <?php foreach (CATEGORIES as $c): ?>
                    <option value="<?= $c ?>" <?= ($_POST['category'] ?? '') === $c ? 'selected' : '' ?>><?= $c ?></option>
                <?php endforeach; ?>
            </select>
        </div>
        <div class="form-group">
            <label for="name">Display Name (optional)</label>
            <input type="text" id="name" name="name" class="form-control" placeholder="e.g. Kick_Close">
        </div>
        <div class="form-group">
            <label>Audio File</label>
            <div class="upload-area" onclick="document.getElementById('fileInput').click()">
                <div class="upload-icon">&#127925;</div>
                <p class="upload-text">Click or drag file here<br><strong>WAV, MP3, TCI</strong> - max <?= MAX_FILE_SIZE / 1024 / 1024 ?> MB</p>
                <p id="fileName" style="margin-top:8px;color:var(--green);font-weight:600;"></p>
            </div>
            <input type="file" name="audio" id="fileInput" class="file-input" accept=".wav,.wave,.mp3,.tci">
        </div>
        <button type="submit" class="btn btn-primary" style="width:100%;">Upload Sample</button>
    </form>
</div>

<script>
const area = document.querySelector('.upload-area');
const input = document.getElementById('fileInput');
const nameEl = document.getElementById('fileName');
input.addEventListener('change', () => { if (input.files.length) nameEl.textContent = input.files[0].name; });
area.addEventListener('dragover', e => { e.preventDefault(); area.classList.add('dragover'); });
area.addEventListener('dragleave', () => area.classList.remove('dragover'));
area.addEventListener('drop', e => { e.preventDefault(); area.classList.remove('dragover'); if (e.dataTransfer.files.length) { input.files = e.dataTransfer.files; nameEl.textContent = e.dataTransfer.files[0].name; } });
</script>

<?php require __DIR__ . '/../includes/footer.php'; ?>
