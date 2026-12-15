import React, { useState, useEffect } from 'react';

const getDefaultHost = () => {
    if (typeof window === 'undefined') return 'localhost:8080';
    const hostname = window.location.hostname || 'localhost';
    const currentPort = window.location.port;
    // Vite hosts the UI on 5173; the database API uses the free local port 8081.
    return `${hostname}:${currentPort === '5173' ? '8081' : (currentPort || '8081')}`;
};

const DEFAULT_HOST = getDefaultHost();

function getSavedHost() {
    const savedHost = sessionStorage.getItem('db_server_host');
    const oldDevHost = `${window.location.hostname}:5173`;
    if (savedHost === oldDevHost) {
        const correctedHost = `${window.location.hostname}:${window.location.port === '5173' ? '8081' : (window.location.port || '8081')}`;
        sessionStorage.setItem('db_server_host', correctedHost);
        return correctedHost;
    }
    return savedHost || DEFAULT_HOST;
}

export default function LoginPage({
    setupRequired,
    onLoginSuccess,
    onServerChange
}) {
    const [isSetupMode, setIsSetupMode] = useState(Boolean(setupRequired));
    const [username, setUsername] = useState('');
    const [password, setPassword] = useState('');
    const [confirmPassword, setConfirmPassword] = useState('');
    const [serverHost, setServerHost] = useState(getSavedHost);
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
        const currentHost = `${window.location.hostname}:${window.location.port}`;
        const devApiHost = `${window.location.hostname}:8081`;
        // Use Vite's proxy during development and the same-origin API in production.
        if (host === currentHost || (import.meta.env.DEV && host === devApiHost)) {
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
                console.error('Auth endpoint returned 404. The server may not support authentication. Ensure you are running the latest server.exe.');
                setError('Could not connect. Please restart the server with the latest build.');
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
            setError('Cannot reach server. Ensure server.exe is running.');
        } finally {
            setLoading(false);
        }
    };

    return (
        <div className="min-h-screen bg-[#F8FAFC] flex flex-col justify-center items-center p-4 selection:bg-[#C19A6B] selection:text-white db-login-screen">
            <div className="w-full max-w-md bg-white border border-[#E2E8F0] rounded-2xl shadow-xl p-8 relative overflow-hidden db-login-card">
                {/* Accent top banner */}
                <div className="absolute top-0 left-0 right-0 h-1.5 bg-[#C19A6B]" />

                {/* Header */}
                <div className="text-center mb-6">
                    <div className="w-14 h-14 mx-auto mb-3.5 rounded-2xl btn-primary flex items-center justify-center text-2xl font-black shadow-lg shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <h1 className="text-xl font-extrabold text-[#1E293B] tracking-tight">
                        Database Login
                    </h1>
                </div>

                {/* Mode Selector Tabs */}
                <div className="flex bg-[#F1F5F9] p-1 rounded-xl mb-5 border border-[#E2E8F0]">
                    <button
                        type="button"
                        onClick={() => { setIsSetupMode(false); setError(''); }}
                        className={`flex-1 py-2 rounded-lg text-xs font-bold transition cursor-pointer flex items-center justify-center gap-1.5 ${!isSetupMode ? 'bg-white text-[#1E293B] shadow-xs' : 'text-[#64748B] hover:text-[#1E293B]'
                            }`}
                    >
                        <i className="fa-solid fa-right-to-bracket"></i>
                        <span>Sign In</span>
                    </button>
                    <button
                        type="button"
                        onClick={() => { setIsSetupMode(true); setError(''); }}
                        className={`flex-1 py-2 rounded-lg text-xs font-bold transition cursor-pointer flex items-center justify-center gap-1.5 ${isSetupMode ? 'btn-primary shadow-xs' : 'text-[#64748B] hover:text-[#1E293B]'
                            }`}
                    >
                        <i className="fa-solid fa-user-shield"></i>
                        <span>Sign Up</span>
                    </button>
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
                <form onSubmit={handleSubmit} className="space-y-4">
                    {/* Server Connection */}
                    <div>
                        <label className="block text-xs font-bold text-[#1E293B] uppercase tracking-wider mb-1.5">
                            Server
                        </label>
                        <div className="relative">
                            <input
                                type="text"
                                value={serverHost}
                                onChange={(e) => setServerHost(e.target.value)}
                                placeholder="localhost:8081"
                                className="w-full bg-[#F1F5F9] text-[#1E293B] border border-[#E2E8F0] rounded-xl pl-9 pr-3.5 py-2.5 text-xs font-semibold outline-none focus:border-[#C19A6B] focus:ring-1 focus:ring-[#C19A6B] transition font-mono"
                            />
                            <i className="fa-solid fa-server absolute left-3 top-3 text-xs text-[#64748B]"></i>
                        </div>
                        <p className="text-[10px] text-[#94A3B8] mt-1">host:port of the database server (e.g. localhost:8081)</p>
                    </div>

                    <div>
                        <label className="block text-xs font-bold text-[#1E293B] uppercase tracking-wider mb-1.5">
                            Username
                        </label>
                        <div className="relative">
                            <input
                                type="text"
                                required
                                value={username}
                                onChange={(e) => setUsername(e.target.value)}
                                placeholder="Enter username"
                                className="w-full bg-[#F1F5F9] text-[#1E293B] border border-[#E2E8F0] rounded-xl pl-9 pr-3.5 py-2.5 text-xs font-semibold outline-none focus:border-[#C19A6B] focus:ring-1 focus:ring-[#C19A6B] transition"
                            />
                            <i className="fa-solid fa-user absolute left-3 top-3 text-xs text-[#64748B]"></i>
                        </div>
                    </div>

                    <div>
                        <label className="block text-xs font-bold text-[#1E293B] uppercase tracking-wider mb-1.5">
                            Password
                        </label>
                        <div className="relative">
                            <input
                                type="password"
                                required
                                value={password}
                                onChange={(e) => setPassword(e.target.value)}
                                placeholder="••••••••••••"
                                className="w-full bg-[#F1F5F9] text-[#1E293B] border border-[#E2E8F0] rounded-xl pl-9 pr-3.5 py-2.5 text-xs font-semibold outline-none focus:border-[#C19A6B] focus:ring-1 focus:ring-[#C19A6B] transition font-mono"
                            />
                            <i className="fa-solid fa-lock absolute left-3 top-3 text-xs text-[#64748B]"></i>
                        </div>
                    </div>

                    {isSetupMode && (
                        <div>
                            <label className="block text-xs font-bold text-[#1E293B] uppercase tracking-wider mb-1.5">
                                Confirm Password
                            </label>
                            <div className="relative">
                                <input
                                    type="password"
                                    required
                                    value={confirmPassword}
                                    onChange={(e) => setConfirmPassword(e.target.value)}
                                    placeholder="••••••••••••"
                                    className="w-full bg-[#F1F5F9] text-[#1E293B] border border-[#E2E8F0] rounded-xl pl-9 pr-3.5 py-2.5 text-xs font-semibold outline-none focus:border-[#C19A6B] focus:ring-1 focus:ring-[#C19A6B] transition font-mono"
                                />
                                <i className="fa-solid fa-shield-check absolute left-3 top-3 text-xs text-[#64748B]"></i>
                            </div>
                            <p className="text-[10px] text-[#64748B] mt-1">Creates the initial admin account for this server.</p>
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
 ./server                               <i className="fa-solid fa-right-to-bracket"></i>
                                <span>Sign In</span>
                            </>
                        )}
                    </button>
                </form>

                {/* Footer */}
                <div className="mt-6 pt-5 border-t border-[#E2E8F0] text-center text-[10px] text-[#94A3B8] font-mono">
                    <span>{serverHost || DEFAULT_HOST}</span>
                </div>
            </div>
        </div>
    );
}
