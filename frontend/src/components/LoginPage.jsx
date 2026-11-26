import React, { useState, useEffect } from 'react';

export default function LoginPage({
    setupRequired,
    onLoginSuccess,
    apiBase
}) {
    const [isSetupMode, setIsSetupMode] = useState(Boolean(setupRequired));
    const [username, setUsername] = useState('root');
    const [password, setPassword] = useState('');
    const [confirmPassword, setConfirmPassword] = useState('');
    const [loading, setLoading] = useState(false);
    const [error, setError] = useState('');
    const [successMsg, setSuccessMsg] = useState('');

    useEffect(() => {
        if (setupRequired) {
            setIsSetupMode(true);
        }
    }, [setupRequired]);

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

        setLoading(true);
        try {
            const endpoint = isSetupMode ? `${apiBase}/auth/setup` : `${apiBase}/auth/login`;
            const payload = { username: username.trim(), password };

            const res = await fetch(endpoint, {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify(payload)
            });

            // Handle old server running without auth endpoints
            if (res.status === 404) {
                setError("Endpoint not found (404): The server currently running on port 8080 is an older version. Please restart your server: in your terminal press Ctrl+C, then run .\\backend\\server.exe (or .\\build\\backend\\server.exe).");
                setLoading(false);
                return;
            }

            const data = await res.json();
            if (res.ok && data.token) {
                setSuccessMsg(data.message || 'Authenticated successfully!');
                onLoginSuccess(data.token, data.user);
            } else {
                if (data.error && data.error.includes("Endpoint not found")) {
                    setError("Old server detected: Please restart server.exe in your terminal (press Ctrl+C, then run .\\backend\\server.exe).");
                } else if (data.setup_required) {
                    setIsSetupMode(true);
                    setError("No root account found on server. Please use the 'First-Time Setup' tab to create your root administrator.");
                } else {
                    setError(data.error || 'Authentication failed. Please check your credentials.');
                }
            }
        } catch (err) {
            setError('Failed to reach backend server on port 8080: ' + err.message + '. Please ensure server.exe is running.');
        } finally {
            setLoading(false);
        }
    };

    return (
        <div className="min-h-screen bg-[#F8FAFC] flex flex-col justify-center items-center p-4 selection:bg-[#C19A6B] selection:text-white">
            <div className="w-full max-w-md bg-white border border-[#E2E8F0] rounded-2xl shadow-xl p-8 relative overflow-hidden">
                {/* Accent top banner */}
                <div className="absolute top-0 left-0 right-0 h-1.5 bg-[#C19A6B]" />

                {/* Brand Header */}
                <div className="text-center mb-6">
                    <div className="w-14 h-14 mx-auto mb-3.5 rounded-2xl btn-primary flex items-center justify-center text-2xl font-black shadow-lg shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <h1 className="text-xl font-extrabold text-[#1E293B] tracking-tight">
                        Relational Database Engine
                    </h1>
                </div>

                {/* Mode Selector Tabs (Sign In vs First-Time Setup / Sign Up) */}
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

                {/* Security Feature Banner
                <div className="mb-5 bg-[#F8FAFC] border border-[#E2E8F0] rounded-xl p-3 flex items-center gap-3">
                    <div className="w-8 h-8 rounded-lg bg-amber-50 border border-amber-200/80 flex items-center justify-center text-amber-700 shrink-0">
                        <i className="fa-solid fa-shield-halved text-sm"></i>
                    </div>
                    <div className="text-[11px] leading-tight">
                        <div className="font-bold text-[#1E293B] flex items-center gap-1.5">
                            <span>SHA-256 Cryptographic Hashing</span>
                            <span className="bg-emerald-100 text-emerald-800 text-[9px] font-bold px-1.5 py-0.2 rounded">SALTED</span>
                        </div>
                        <span className="text-[#64748B]">
                            {isSetupMode 
                                ? 'Sets up root credentials hashed with random cryptographic salt.' 
                                : 'Credentials are cryptographically verified with 24h session tokens.'
                            }
                        </span>
                    </div>
                </div> */}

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
                                placeholder="e.g. root, admin..."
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
                            <p className="text-[10px] text-[#64748B] mt-1">This will initialize the database engine with this master superadmin account.</p>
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
                                <span>Processing...</span>
                            </>
                        ) : isSetupMode ? (
                            <>
                                <i className="fa-solid fa-key"></i>
                                <span>Initialize Root & Sign In</span>
                            </>
                        ) : (
                            <>
                                <i className="fa-solid fa-right-to-bracket"></i>
                                <span>Sign In to Database</span>
                            </>
                        )}
                    </button>
                </form>

                {/* Footer Info */}
                <div className="mt-6 pt-5 border-t border-[#E2E8F0] text-center text-[11px] text-[#64748B]">
                    <span>Relational Database Engine v2.0 • Slotted Pages • B+ Trees</span>
                </div>
            </div>
        </div>
    );
}
