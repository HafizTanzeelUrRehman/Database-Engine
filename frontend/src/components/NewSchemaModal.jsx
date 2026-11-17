import React, { useState } from 'react';

export default function NewSchemaModal({
    show,
    onClose,
    onCreateSchema
}) {
    const [name, setName] = useState('');

    if (!show) return null;

    const handleSubmit = (e) => {
        e.preventDefault();
        const trimmed = name.trim().toLowerCase().replace(/[^a-z0-9_]/g, '_');
        if (trimmed) {
            onCreateSchema(trimmed);
            setName('');
            onClose();
        }
    };

    return (
        <div 
            className="fixed inset-0 bg-black/50 backdrop-blur-xs z-[100] flex items-center justify-center p-4"
            onClick={(e) => {
                if (e.target === e.currentTarget) onClose();
            }}
        >
            <div className="bg-white border border-modal-border rounded-2xl max-w-md w-full p-6 shadow-2xl flex flex-col gap-4">
                <div className="flex items-center justify-between border-b border-modal-border pb-3">
                    <div className="flex items-center gap-2.5">
                        <div className="w-9 h-9 rounded-xl btn-chip flex items-center justify-center font-bold text-base shadow-2xs">
                            <i className="fa-solid fa-database table-accent-text"></i>
                        </div>
                        <div>
                            <h3 className="font-extrabold text-base text-table-text">Create New Database / Schema</h3>
                            <p className="text-xs text-[#64748B]">Equivalent to MySQL <code className="font-mono table-accent-text font-bold">CREATE SCHEMA</code></p>
                        </div>
                    </div>
                    <button 
                        type="button"
                        onClick={onClose} 
                        className="text-[#64748B] hover:text-table-text transition p-1 cursor-pointer"
                    >
                        <i className="fa-solid fa-xmark text-lg"></i>
                    </button>
                </div>

                <form onSubmit={handleSubmit} className="flex flex-col gap-4">
                    <div className="flex flex-col gap-1.5">
                        <label className="text-xs text-table-text font-bold">
                            Schema / Database Name:
                        </label>
                        <input 
                            type="text" 
                            required
                            autoFocus
                            value={name}
                            onChange={(e) => setName(e.target.value)}
                            placeholder="e.g. ecommerce, healthcare, library"
                            className="bg-white border border-modal-input-border input-theme-focus rounded-lg px-3.5 py-2 text-sm text-table-text outline-none font-mono"
                        />
                        <span className="text-[11px] text-[#64748B]">
                            Will create an isolated storage directory in <code className="font-mono table-accent-text font-bold">data/{name || '<name>'}/</code>
                        </span>
                    </div>

                    <div className="flex items-center gap-2 flex-wrap">
                        <span className="text-xs text-[#64748B] font-semibold">Quick Suggestions:</span>
                        {['analytics', 'finance', 'inventory', 'warehouse'].map(s => (
                            <button
                                key={s}
                                type="button"
                                onClick={() => setName(s)}
                                className="text-[11px] font-mono btn-chip px-2.5 py-1 rounded-md transition font-bold cursor-pointer"
                            >
                                {s}
                            </button>
                        ))}
                    </div>

                    <div className="flex items-center justify-end gap-2.5 pt-3 border-t border-modal-border">
                        <button 
                            type="button" 
                            onClick={onClose}
                            className="px-4 py-2 bg-stone-100 hover:bg-stone-200 text-[#64748B] text-xs font-bold rounded-lg transition cursor-pointer"
                        >
                            Cancel
                        </button>
                        <button 
                            type="submit"
                            className="px-5 py-2 btn-primary text-xs font-extrabold rounded-lg transition shadow-sm uppercase tracking-wider cursor-pointer"
                        >
                            Create Database
                        </button>
                    </div>
                </form>
            </div>
        </div>
    );
}
