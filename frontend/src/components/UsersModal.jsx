import React, { useState, useEffect } from 'react';

export default function UsersModal({
    isOpen,
    onClose,
    apiBase,
    sessionToken,
    currentUser,
    onLog
}) {
    const [users, setUsers] = useState([]);
    const [loading, setLoading] = useState(false);
    const [newUsername, setNewUsername] = useState('');
    const [newPassword, setNewPassword] = useState('');
    const [newRole, setNewRole] = useState('read_write');
    const [error, setError] = useState('');
    const [successMsg, setSuccessMsg] = useState('');

    const fetchUsers = async () => {
        setLoading(true);
        setError('');
        try {
            const res = await fetch(`${apiBase}/auth/users`, {
                headers: {
                    'Authorization': `Bearer ${sessionToken}`,
                    'X-Session-Token': sessionToken
                }
            });
            const data = await res.json();
            if (res.ok && data.users) {
                setUsers(data.users);
            } else {
                setError(data.error || 'Failed to fetch users');
            }
        } catch (err) {
            setError(err.message);
        } finally {
            setLoading(false);
        }
    };

    useEffect(() => {
        if (isOpen) {
            fetchUsers();
            setError('');
            setSuccessMsg('');
        }
    }, [isOpen]);

    const handleCreateUser = async (e) => {
        e.preventDefault();
        setError('');
        setSuccessMsg('');

        if (!newUsername.trim() || !newPassword) {
            setError('Username and password are required');
            return;
        }

        try {
            const res = await fetch(`${apiBase}/auth/users`, {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                    'Authorization': `Bearer ${sessionToken}`,
                    'X-Session-Token': sessionToken
                },
                body: JSON.stringify({
                    username: newUsername.trim(),
                    password: newPassword,
                    role: newRole
                })
            });
            const data = await res.json();
            if (res.ok) {
                setSuccessMsg(`User '${newUsername}' created successfully.`);
                setNewUsername('');
                setNewPassword('');
                if (onLog) onLog(`Database user '${newUsername}' created with role '${newRole}'`, 'success');
                fetchUsers();
            } else {
                setError(data.error || 'Failed to create user');
            }
        } catch (err) {
            setError(err.message);
        }
    };

    const handleDeleteUser = async (username) => {
        if (!window.confirm(`Are you sure you want to delete user '${username}'?`)) return;
        try {
            const res = await fetch(`${apiBase}/auth/users/${username}`, {
                method: 'DELETE',
                headers: {
                    'Authorization': `Bearer ${sessionToken}`,
                    'X-Session-Token': sessionToken
                }
            });
            const data = await res.json();
            if (res.ok) {
                setSuccessMsg(`User '${username}' deleted.`);
                if (onLog) onLog(`User '${username}' removed from database`, 'info');
                fetchUsers();
            } else {
                setError(data.error || 'Failed to delete user');
            }
        } catch (err) {
            setError(err.message);
        }
    };

    if (!isOpen) return null;

    return (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/40 backdrop-blur-xs p-4">
            <div className="bg-white border border-[color:var(--line,#E9E2E6)] rounded-2xl shadow-2xl w-full max-w-xl overflow-hidden animate-in fade-in zoom-in-95 duration-150">
                {/* Header */}
                <div className="p-4 border-b border-[color:var(--line,#E9E2E6)] bg-[color:var(--studio-surface,#FCFAFB)] flex items-center justify-between">
                    <div className="flex items-center gap-2.5">
                        <div className="w-8 h-8 rounded-lg btn-primary flex items-center justify-center text-sm font-bold shadow-xs">
                            <i className="fa-solid fa-users-gear"></i>
                        </div>
                        <div>
                            <h3 className="font-extrabold text-sm text-[color:var(--ink,#31252E)]">
                                Database User Management
                            </h3>
                            <p className="text-[10px] text-[color:var(--studio-muted,#70616C)]">
                                Manage database users and access roles
                            </p>
                        </div>
                    </div>
                    <button
                        onClick={onClose}
                        className="text-[color:var(--studio-muted,#70616C)] hover:text-[color:var(--ink,#31252E)] p-1.5 rounded-lg hover:bg-[#F1F5F9] transition cursor-pointer"
                    >
                        <i className="fa-solid fa-xmark text-sm"></i>
                    </button>
                </div>

                <div className="p-5 space-y-5 max-h-[80vh] overflow-y-auto custom-scrollbar">
                    {/* Status feedback */}
                    {error && (
                        <div className="p-3 bg-rose-50 border border-rose-200 text-rose-700 text-xs rounded-xl font-medium flex items-center gap-2">
                            <i className="fa-solid fa-circle-exclamation shrink-0"></i>
                            <span>{error}</span>
                        </div>
                    )}
                    {successMsg && (
                        <div className="p-3 bg-emerald-50 border border-emerald-200 text-emerald-700 text-xs rounded-xl font-medium flex items-center gap-2">
                            <i className="fa-solid fa-circle-check shrink-0"></i>
                            <span>{successMsg}</span>
                        </div>
                    )}

                    {/* Create New User Form */}
                    <div className="bg-[color:var(--studio-surface,#FCFAFB)] border border-[color:var(--line,#E9E2E6)] rounded-xl p-4">
                        <h4 className="text-xs font-extrabold text-[color:var(--ink,#31252E)] uppercase tracking-wider mb-3 flex items-center gap-1.5">
                            <i className="fa-solid fa-user-plus text-[color:var(--accent,#843E70)]"></i>
                            <span>Add New Database User</span>
                        </h4>
                        <form onSubmit={handleCreateUser} className="grid grid-cols-1 md:grid-cols-3 gap-3">
                            <div>
                                <label className="block text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] mb-1">Username</label>
                                <input
                                    type="text"
                                    required
                                    placeholder="Enter username"
                                    value={newUsername}
                                    onChange={(e) => setNewUsername(e.target.value)}
                                    className="w-full bg-white border border-[color:var(--line,#EAE2E7)] rounded-lg px-2.5 py-1.5 text-xs text-[color:var(--ink,#30252D)] outline-none focus:border-[color:var(--accent,#843E70)]"
                                />
                            </div>
                            <div>
                                <label className="block text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] mb-1">Password</label>
                                <input
                                    type="password"
                                    required
                                    placeholder="••••••••"
                                    value={newPassword}
                                    onChange={(e) => setNewPassword(e.target.value)}
                                    className="w-full bg-white border border-[color:var(--line,#EAE2E7)] rounded-lg px-2.5 py-1.5 text-xs text-[color:var(--ink,#30252D)] outline-none focus:border-[color:var(--accent,#843E70)] font-mono"
                                />
                            </div>
                            <div>
                                <label className="block text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] mb-1">Role</label>
                                <select
                                    value={newRole}
                                    onChange={(e) => setNewRole(e.target.value)}
                                    className="w-full bg-white border border-[color:var(--line,#EAE2E7)] rounded-lg px-2.5 py-1.5 text-xs text-[color:var(--ink,#30252D)] outline-none focus:border-[color:var(--accent,#843E70)] font-medium"
                                >
                                    <option value="read_write">Read / Write</option>
                                    <option value="read_only">Read Only</option>
                                    <option value="admin">Admin</option>
                                </select>
                            </div>
                            <div className="md:col-span-3 flex justify-end">
                                <button
                                    type="submit"
                                    className="btn-primary px-4 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 cursor-pointer shadow-xs"
                                >
                                    <i className="fa-solid fa-plus text-[10px]"></i>
                                    <span>Create User</span>
                                </button>
                            </div>
                        </form>
                    </div>

                    {/* Users List */}
                    <div>
                        <div className="flex items-center justify-between mb-2">
                            <h4 className="text-xs font-extrabold text-[color:var(--ink,#31252E)] uppercase tracking-wider flex items-center gap-1.5">
                                <i className="fa-solid fa-users text-[color:var(--studio-muted,#70616C)]"></i>
                                <span>Registered Database Users ({users.length})</span>
                            </h4>
                            <button
                                onClick={fetchUsers}
                                title="Refresh Users"
                                className="text-[11px] text-[color:var(--studio-muted,#70616C)] hover:text-[color:var(--ink,#31252E)] cursor-pointer"
                            >
                                <i className="fa-solid fa-arrows-rotate mr-1"></i> Refresh
                            </button>
                        </div>

                        {loading ? (
                            <div className="text-center py-6 text-xs text-[color:var(--studio-muted,#70616C)]">
                                <i className="fa-solid fa-spinner fa-spin mr-1.5"></i> Loading users...
                            </div>
                        ) : (
                            <div className="border border-[color:var(--line,#E9E2E6)] rounded-xl overflow-hidden">
                                <table className="w-full text-left text-xs">
                                    <thead className="bg-[color:var(--studio-surface,#FCFAFB)] border-b border-[color:var(--line,#E9E2E6)] text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase">
                                        <tr>
                                            <th className="py-2.5 px-3">Username</th>
                                            <th className="py-2.5 px-3">Role</th>
                                            <th className="py-2.5 px-3">Created</th>
                                            <th className="py-2.5 px-3 text-right">Actions</th>
                                        </tr>
                                    </thead>
                                    <tbody className="divide-y divide-[color:var(--line,#E9E2E6)]">
                                        {users.map(u => (
                                            <tr key={u.username} className="hover:bg-[color:var(--studio-surface,#FCFAFB)] transition">
                                                <td className="py-2.5 px-3 font-bold text-[color:var(--ink,#31252E)] flex items-center gap-2">
                                                    <i className={`fa-solid ${u.role === 'admin' ? 'fa-user-shield text-[color:var(--accent,#653052)]' : 'fa-user text-slate-400'} text-xs`}></i>
                                                    <span>{u.username}</span>
                                                    {u.username === currentUser?.username && (
                                                        <span className="text-[9px] bg-slate-100 text-slate-600 px-1.5 py-0.2 rounded font-mono font-bold">You</span>
                                                    )}
                                                </td>
                                                <td className="py-2.5 px-3">
                                                    <span className={`px-2 py-0.5 rounded text-[10px] font-bold font-mono ${
                                                        u.role === 'admin' 
                                                            ? 'bg-amber-100 text-amber-900 border border-amber-300' 
                                                            : u.role === 'read_only'
                                                                ? 'bg-sky-100 text-sky-800 border border-sky-200'
                                                                : 'bg-emerald-100 text-emerald-800 border border-emerald-200'
                                                    }`}>
                                                        {u.role}
                                                    </span>
                                                </td>
                                                <td className="py-2.5 px-3">
                                                    <span className="text-[10px] font-mono text-[color:var(--studio-muted,#70616C)]">
                                                        {u.created_at || '—'}
                                                    </span>
                                                </td>
                                                <td className="py-2.5 px-3 text-right">
                                                    {u.username !== 'root' && u.username !== currentUser?.username && (
                                                        <button
                                                            onClick={() => handleDeleteUser(u.username)}
                                                            title={`Delete ${u.username}`}
                                                            className="text-rose-600 hover:text-rose-800 hover:bg-rose-50 p-1.5 rounded transition cursor-pointer"
                                                        >
                                                            <i className="fa-solid fa-trash-can text-xs"></i>
                                                        </button>
                                                    )}
                                                </td>
                                            </tr>
                                        ))}
                                    </tbody>
                                </table>
                            </div>
                        )}
                    </div>
                </div>

                <div className="p-3 border-t border-[color:var(--line,#E9E2E6)] bg-[color:var(--studio-surface,#FCFAFB)] flex justify-end">
                    <button
                        onClick={onClose}
                        className="bg-white hover:bg-slate-100 text-[color:var(--ink,#31252E)] border border-[color:var(--line,#E9E2E6)] px-4 py-1.5 rounded-lg text-xs font-bold transition cursor-pointer"
                    >
                        Close
                    </button>
                </div>
            </div>
        </div>
    );
}
