<?php
require_once __DIR__ . '/../includes/auth.php';
requireLogin();

$user = currentUser();
$success = '';
$error = '';

if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $current = $_POST['current_password'] ?? '';
    $new = $_POST['new_password'] ?? '';
    $confirm = $_POST['confirm_password'] ?? '';

    if (strlen($new) < 6) {
        $error = 'New password must be at least 6 characters.';
    } elseif ($new !== $confirm) {
        $error = 'New passwords do not match.';
    } elseif (!changePassword($user['id'], $current, $new)) {
        $error = 'Current password is incorrect.';
    } else {
        $success = 'Password changed successfully.';
    }
}

$pageTitle = 'Security';
$activePage = 'security';
require __DIR__ . '/../includes/header.php';
?>

<div class="card">
    <h2 class="card-title">Security - Change Password</h2>
    <?php if ($success): ?><div class="alert alert-success"><?= $success ?></div><?php endif; ?>
    <?php if ($error): ?><div class="alert alert-error"><?= $error ?></div><?php endif; ?>

    <form method="POST">
        <div class="form-group">
            <label for="current_password">Current Password</label>
            <input type="password" id="current_password" name="current_password" class="form-control" required>
        </div>
        <div class="form-group">
            <label for="new_password">New Password</label>
            <input type="password" id="new_password" name="new_password" class="form-control" required minlength="6">
        </div>
        <div class="form-group">
            <label for="confirm_password">Confirm New Password</label>
            <input type="password" id="confirm_password" name="confirm_password" class="form-control" required>
        </div>
        <button type="submit" class="btn btn-orange">Change Password</button>
    </form>
</div>

<div class="card">
    <h2 class="card-title">Session Info</h2>
    <p style="color:var(--text-dim);font-size:14px;">
        Logged in as: <strong style="color:var(--text)"><?= htmlspecialchars($user['username']) ?></strong><br>
        Session started: <strong style="color:var(--text)"><?= date('M j, Y g:i A', $_SESSION['login_time'] ?? time()) ?></strong>
    </p>
</div>

<?php require __DIR__ . '/../includes/footer.php'; ?>
