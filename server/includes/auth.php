<?php
require_once __DIR__ . '/db.php';

function isLoggedIn(): bool {
    return !empty($_SESSION['user_id']);
}

function requireLogin(): void {
    if (!isLoggedIn()) {
        header('Location: /admin/login.php');
        exit;
    }
}

function currentUser(): ?array {
    if (!isLoggedIn()) return null;
    $stmt = getDB()->prepare('SELECT id, username, display_name, created_at FROM users WHERE id = ?');
    $stmt->execute([$_SESSION['user_id']]);
    return $stmt->fetch() ?: null;
}

function attemptLogin(string $username, string $password): bool {
    $stmt = getDB()->prepare('SELECT id, password FROM users WHERE username = ?');
    $stmt->execute([$username]);
    $user = $stmt->fetch();
    if ($user && password_verify($password, $user['password'])) {
        $_SESSION['user_id'] = $user['id'];
        $_SESSION['login_time'] = time();
        return true;
    }
    return false;
}

function logout(): void {
    $_SESSION = [];
    session_destroy();
}

function changePassword(int $userId, string $current, string $new): bool {
    $stmt = getDB()->prepare('SELECT password FROM users WHERE id = ?');
    $stmt->execute([$userId]);
    $user = $stmt->fetch();
    if (!$user || !password_verify($current, $user['password'])) return false;
    $hash = password_hash($new, PASSWORD_BCRYPT);
    $stmt = getDB()->prepare('UPDATE users SET password = ?, updated_at = NOW() WHERE id = ?');
    $stmt->execute([$hash, $userId]);
    return true;
}

function updateProfile(int $userId, string $displayName): bool {
    $stmt = getDB()->prepare('UPDATE users SET display_name = ?, updated_at = NOW() WHERE id = ?');
    return $stmt->execute([$displayName, $userId]);
}
