import React, { useState, useEffect } from 'react';

const DEFAULT_HOST = typeof window !== 'undefined'
    ? `${window.location.hostname}:${window.location.port || '8080'}`
    : 'localhost:8080';

export default function LoginPage({
    setupRequired,
    onLoginSuccess,
    onServerChange
}) {
    const [isSetupMode, setIsSetupMode] = useState(Boolean(setupRequired));
    const [username, setUsername] = useState('');
    const [password, setPassword] = useState('');
    const [confirmPassword, setConfirmPassword] = useState('');
    const [serverHost, setServerHost] = useState(() => sessionStorage.getItem('db_server_host') || DEFAULT_HOST);
    const [loading, setLoading] = useState(false);
    const [error, setError] = useState('');
    const [successMsg, setSuccessMsg] = useState('');

    useEffect(() => {
        if (setupRequired) {
            setIsSetupMode(true);
        }
    }, [setupRequired]);

    const getApiBase = () => {
        const host = serverHost.trim() || DEFAULT_HOST;
        // If we're on the same host:port, use relative path
        if (typeof window !== 'undefined' && host === `${window.location.hostname}:${window.location.port}`) {
            return '/api';
        }
        return `http://${host}/api`;
    };

    const handleSubmit = async (e) => {
        e.preventDefault();
        setError('');
        setSuccessMsg('');

        if (!username.trim() || !password) {
            setError('Please provide both username and password.');
            return;
        }

        if (isSetupMode) {
            if (password.length < 4) {
                setError('Password must be at least 4 characters long.');
                return;
            }
            if (password !== confirmPassword) {
                setError('Passwords do not match.');
                return;
            }
        }

        const apiBase = getApiBase();
        setLoading(true);
        try {
            const endpoint = isSetupMode ? `${apiBase}/auth/setup` : `${apiBase}/auth/login`;
            const payload = { username: username.trim(), password };

            const res = await fetch(endpoint, {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify(payload)
            });

            if (res.status === 404) {
                console.error('Authentication endpoint was not found on the selected database server.');
                setError('Could not connect. Check the database connection and try again.');
                setLoading(false);
                return;
            }

            const data = await res.json();
            if (res.ok && data.token) {
                // Save chosen server host
                sessionStorage.setItem('db_server_host', serverHost.trim());
                if (onServerChange) onServerChange(apiBase);
                onLoginSuccess(data.token, data.user);
            } else {
                if (data.setup_required) {
                    setIsSetupMode(true);
                    setError('No users found. Please create an admin account first.');
                } else {
                    setError(data.error || 'Invalid username or password.');
                }
            }
        } catch (err) {
            console.error('Login connection error:', err);
            setError('Could not reach the database. Check the connection and try again.');
        } finally {
            setLoading(false);
        }
    };

    return (
        <div className="login-shell min-h-screen flex flex-col justify-center items-center p-4 selection:bg-[color:var(--accent,#843E70)] selection:text-white">
            <div className="login-card w-full max-w-md bg-white border border-[color:var(--line,#EAE2E7)] rounded-2xl shadow-xl p-8 relative overflow-hidden">
                {/* Accent top banner */}
                <div className="absolute top-0 left-0 right-0 h-1.5 bg-gradient-to-r from-[color:var(--accent,#843E70)] via-[color:var(--camel,#A65C8A)] to-[color:var(--camel-light,#BF81A4)]" />

                {/* Header */}
                <div className="text-center mb-7">
                    <div className="w-14 h-14 mx-auto mb-4 rounded-2xl btn-primary flex items-center justify-center text-2xl font-black shadow-lg shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <h1 className="text-2xl font-extrabold text-[color:var(--ink,#30252D)] tracking-tight">
                        {isSetupMode ? 'Create your account' : 'Welcome back'}
                    </h1>
                    <p className="text-sm text-[#766D68] mt-1.5">{isSetupMode ? 'Set up your database workspace.' : 'Sign in to manage your data.'}</p>
                </div>

                {/* Error Banner */}
                {error && (
                    <div className="mb-5 p-3 rounded-xl bg-rose-50 border border-rose-200 text-rose-700 text-xs font-semibold flex items-start gap-2 leading-relaxed">
                        <i className="fa-solid fa-circle-exclamation mt-0.5 shrink-0"></i>
                        <span>{error}</span>
                    </div>
                )}

                {/* Success Banner */}
                {successMsg && (
                    <div className="mb-5 p-3 rounded-xl bg-emerald-50 border border-emerald-200 text-emerald-700 text-xs font-semibold flex items-center gap-2">
                        <i className="fa-solid fa-circle-check shrink-0"></i>
                        <span>{successMsg}</span>
                    </div>
                )}

                {/* Auth Form */}
                <form onSubmit={handleSubmit} className="space-y-5">
                    {/* Server Connection */}
                    <details className="login-connection-settings">
                        <summary>Connection settings</summary>
                        <div className="relative mt-2">
                            <input type="text" value={serverHost} onChange={(e) => setServerHost(e.target.value)} placeholder="localhost:8080" aria-label="Database server address" />
                            <i className="fa-solid fa-server absolute left-3 top-3 text-xs text-[#8B7E77]"></i>
                        </div>
                    </details>

                    <div>
                        <label className="block text-sm font-semibold text-[#3E3531] mb-2">
                            Username
                        </label>
                        <div className="relative">
                            <input
                                type="text"
                                required
                                value={username}
                                onChange={(e) => setUsername(e.target.value)}
                                placeholder="Enter username"
                                className="w-full bg-[color:var(--studio-surface,#FCFAFB)] text-[color:var(--ink,#30252D)] border border-[color:var(--line,#EAE2E7)] rounded-xl pl-10 pr-3.5 py-3 text-sm font-medium outline-none focus:border-[color:var(--accent,#843E70)] focus:ring-2 focus:ring-[color:var(--studio-ring,rgba(132,62,112,0.15))] transition"
                            />
                            <i className="fa-solid fa-user absolute left-3 top-3 text-xs text-[color:var(--studio-muted,#70616C)]"></i>
                        </div>
                    </div>

                    <div>
                        <label className="block text-sm font-semibold text-[#3E3531] mb-2">
                            Password
                        </label>
                        <div className="relative">
                            <input
                                type="password"
                                required
                                value={password}
                                onChange={(e) => setPassword(e.target.value)}
                                placeholder="••••••••••••"
                                className="w-full bg-[color:var(--studio-surface,#FCFAFB)] text-[color:var(--ink,#30252D)] border border-[color:var(--line,#EAE2E7)] rounded-xl pl-10 pr-3.5 py-3 text-sm font-medium outline-none focus:border-[color:var(--accent,#843E70)] focus:ring-2 focus:ring-[color:var(--studio-ring,rgba(132,62,112,0.15))] transition font-mono"
                            />
                            <i className="fa-solid fa-lock absolute left-3 top-3 text-xs text-[color:var(--studio-muted,#70616C)]"></i>
                        </div>
                    </div>

                    {isSetupMode && (
                        <div>
                            <label className="block text-sm font-semibold text-[#3E3531] mb-2">
                                Confirm Password
                            </label>
                            <div className="relative">
                                <input
                                    type="password"
                                    required
                                    value={confirmPassword}
                                    onChange={(e) => setConfirmPassword(e.target.value)}
                                    placeholder="••••••••••••"
                                    className="w-full bg-[color:var(--studio-surface,#FCFAFB)] text-[color:var(--ink,#30252D)] border border-[color:var(--line,#EAE2E7)] rounded-xl pl-10 pr-3.5 py-3 text-sm font-medium outline-none focus:border-[color:var(--accent,#843E70)] focus:ring-2 focus:ring-[color:var(--studio-ring,rgba(132,62,112,0.15))] transition font-mono"
                                />
                                <i className="fa-solid fa-shield-check absolute left-3 top-3 text-xs text-[color:var(--studio-muted,#70616C)]"></i>
                            </div>
                            <p className="text-[10px] text-[color:var(--studio-muted,#70616C)] mt-1">Creates the initial admin account for this server.</p>
                        </div>
                    )}

                    <button
                        type="submit"
                        disabled={loading}
                        className="w-full btn-primary py-3 rounded-xl text-xs font-extrabold shadow-md transition flex items-center justify-center gap-2 cursor-pointer mt-2 disabled:opacity-60"
                    >
                        {loading ? (
                            <>
                                <i className="fa-solid fa-spinner fa-spin"></i>
                                <span>Connecting...</span>
                            </>
                        ) : isSetupMode ? (
                            <>
                                <i className="fa-solid fa-key"></i>
                                <span>Create Admin & Sign In</span>
                            </>
                        ) : (
                            <>
                                <i className="fa-solid fa-right-to-bracket"></i>
                                <span>Sign In</span>
                            </>
                        )}
                    </button>
                </form>

            </div>
        </div>
    );
}
