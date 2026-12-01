<?php
require_once __DIR__ . '/../includes/auth.php';
requireLogin();

$user = currentUser();
$success = '';
$error = '';

if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $displayName = trim($_POST['display_name'] ?? '');
    if ($displayName === '') {
        $error = 'Display name cannot be empty.';
    } elseif (updateProfile($user['id'], $displayName)) {
        $success = 'Profile updated.';
        $user = currentUser();
    } else {
        $error = 'Failed to update profile.';
    }
}

$pageTitle = 'Profile';
$activePage = 'profile';
require __DIR__ . '/../includes/header.php';
?>

<div class="card">
    <h2 class="card-title">Profile</h2>
    <?php if ($success): ?><div class="alert alert-success"><?= $success ?></div><?php endif; ?>
    <?php if ($error): ?><div class="alert alert-error"><?= $error ?></div><?php endif; ?>

    <form method="POST">
        <div class="form-group">
            <label>Username</label>
            <input type="text" class="form-control" value="<?= htmlspecialchars($user['username']) ?>" disabled>
        </div>
        <div class="form-group">
            <label for="display_name">Display Name</label>
            <input type="text" id="display_name" name="display_name" class="form-control"
                   value="<?= htmlspecialchars($user['display_name']) ?>" required>
        </div>
        <div class="form-group">
            <label>Member Since</label>
            <input type="text" class="form-control" value="<?= date('F j, Y', strtotime($user['created_at'])) ?>" disabled>
        </div>
        <button type="submit" class="btn btn-primary">Save Changes</button>
    </form>
</div>

<?php require __DIR__ . '/../includes/footer.php'; ?>
