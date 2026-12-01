<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title><?= htmlspecialchars($pageTitle ?? 'B Trigger') ?> - B Trigger Admin</title>
    <link rel="stylesheet" href="/public/css/style.css">
</head>
<body>
<?php if (isLoggedIn()): ?>
<nav class="navbar">
    <div class="nav-brand">
        <span class="logo">B</span>
        <span class="brand-text">B Trigger Admin</span>
    </div>
    <div class="nav-links">
        <a href="/admin/dashboard.php" class="<?= ($activePage ?? '') === 'dashboard' ? 'active' : '' ?>">Dashboard</a>
        <a href="/admin/upload.php" class="<?= ($activePage ?? '') === 'upload' ? 'active' : '' ?>">Upload</a>
        <a href="/admin/profile.php" class="<?= ($activePage ?? '') === 'profile' ? 'active' : '' ?>">Profile</a>
        <a href="/admin/security.php" class="<?= ($activePage ?? '') === 'security' ? 'active' : '' ?>">Security</a>
        <a href="/admin/logout.php" class="nav-logout">Logout</a>
    </div>
</nav>
<?php endif; ?>
<main class="container">
