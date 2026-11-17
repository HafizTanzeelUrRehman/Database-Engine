/** @type {import('tailwindcss').Config} */
export default {
  content: [
    "./index.html",
    "./src/**/*.{js,ts,jsx,tsx}",
  ],
  theme: {
    extend: {
      colors: {
        sidepane: {
          DEFAULT: 'var(--sidepane-bg)',
          header: 'var(--sidepane-header-bg)',
          border: 'var(--sidepane-border)',
          text: 'var(--sidepane-text)',
          muted: 'var(--sidepane-text-muted)',
          hover: 'var(--sidepane-hover-bg)',
          active: 'var(--sidepane-active-item-bg)',
          'active-text': 'var(--sidepane-active-item-text)',
          status: 'var(--sidepane-status-bg)',
          'status-border': 'var(--sidepane-status-border)',
          'status-text': 'var(--sidepane-status-text)',
        },
        btn: {
          primary: 'var(--btn-primary-bg)',
          'primary-hover': 'var(--btn-primary-hover)',
          'primary-text': 'var(--btn-primary-text)',
        },
        navbar: {
          bg: 'var(--navbar-bg)',
          border: 'var(--navbar-border)',
          text: 'var(--navbar-text)',
          accent: 'var(--navbar-accent-icon)',
        },
        table: {
          accent: 'var(--table-accent)',
          border: 'var(--table-border)',
          header: 'var(--table-header-bg)',
          text: 'var(--table-text)',
        },
        tree: {
          border: 'var(--tree-border)',
          connector: 'var(--tree-connector)',
          'internal-bg': 'var(--tree-internal-bg)',
          'leaf-bg': 'var(--tree-leaf-bg)',
        },
        sql: {
          editor: 'var(--sql-editor-bg)',
          'editor-border': 'var(--sql-editor-border)',
          'editor-text': 'var(--sql-editor-text)',
          'focus-border': 'var(--sql-editor-focus-border)',
          badge: 'var(--sql-shortcut-badge-bg)',
        },
      },
      fontFamily: {
        sans: ['"Plus Jakarta Sans"', 'sans-serif'],
        mono: ['"JetBrains Mono"', 'monospace'],
      },
    },
  },
  plugins: [],
}
