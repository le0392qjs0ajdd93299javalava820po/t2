/**
 * Theme Manager for LavaShell UI
 * Handles dark/light mode and theme preferences
 */

class ThemeManager {
    constructor() {
        this.theme = 'dark';
        this.autoDetect = true;
        this.storageKey = 'ls_ui_theme';
        this.init();
    }

    init() {
        // Load saved theme preference
        this.loadTheme();
        
        // Apply theme
        this.applyTheme();
        
        // Setup theme toggle listener
        this.setupListeners();
        
        // Auto-detect system theme if enabled
        if (this.autoDetect) {
            this.setupSystemThemeListener();
        }
    }

    loadTheme() {
        try {
            const saved = localStorage.getItem(this.storageKey);
            if (saved) {
                const data = JSON.parse(saved);
                this.theme = data.theme || 'dark';
                this.autoDetect = data.autoDetect !== false;
            }
        } catch (error) {
            console.warn('Failed to load theme:', error);
        }
    }

    saveTheme() {
        try {
            const data = {
                theme: this.theme,
                autoDetect: this.autoDetect,
                timestamp: Date.now()
            };
            localStorage.setItem(this.storageKey, JSON.stringify(data));
        } catch (error) {
            console.warn('Failed to save theme:', error);
        }
    }

    applyTheme() {
        // Remove existing theme classes
        document.body.classList.remove('light-mode', 'dark-mode');
        
        // Apply current theme
        document.body.classList.add(`${this.theme}-mode`);
        
        // Update CSS variables if needed
        this.updateCSSVariables();
        
        // Dispatch theme change event
        this.dispatchThemeChange();
    }

    updateCSSVariables() {
        const root = document.documentElement;
        
        if (this.theme === 'light') {
            root.style.setProperty('--text-primary', '#1a1a2e');
            root.style.setProperty('--text-secondary', '#2d3748');
            root.style.setProperty('--text-muted', '#718096');
            root.style.setProperty('--bg-card', 'rgba(255, 255, 255, 0.95)');
            root.style.setProperty('--bg-secondary', '#f7fafc');
            root.style.setProperty('--bg-tertiary', '#e2e8f0');
            root.style.setProperty('--border-color', '#cbd5e0');
            root.style.setProperty('--shadow-color', 'rgba(0, 0, 0, 0.1)');
        } else {
            // Reset to default dark mode variables
            root.style.removeProperty('--text-primary');
            root.style.removeProperty('--text-secondary');
            root.style.removeProperty('--text-muted');
            root.style.removeProperty('--bg-card');
            root.style.removeProperty('--bg-secondary');
            root.style.removeProperty('--bg-tertiary');
            root.style.removeProperty('--border-color');
            root.style.removeProperty('--shadow-color');
        }
    }

    toggleTheme() {
        this.theme = this.theme === 'dark' ? 'light' : 'dark';
        this.applyTheme();
        this.saveTheme();
    }

    setTheme(theme) {
        if (['dark', 'light'].includes(theme)) {
            this.theme = theme;
            this.applyTheme();
            this.saveTheme();
        }
    }

    setAutoDetect(enabled) {
        this.autoDetect = enabled;
        if (enabled) {
            this.setupSystemThemeListener();
            this.applySystemTheme();
        }
        this.saveTheme();
    }

    setupSystemThemeListener() {
        // Listen for system theme changes
        if (window.matchMedia) {
            const mediaQuery = window.matchMedia('(prefers-color-scheme: light)');
            
            // Handle initial change
            this.handleSystemThemeChange(mediaQuery);
            
            // Listen for changes
            mediaQuery.addEventListener('change', (e) => {
                this.handleSystemThemeChange(e);
            });
        }
    }

    handleSystemThemeChange(e) {
        if (this.autoDetect) {
            const systemTheme = e.matches ? 'light' : 'dark';
            if (systemTheme !== this.theme) {
                this.setTheme(systemTheme);
            }
        }
    }

    applySystemTheme() {
        if (window.matchMedia && this.autoDetect) {
            const isLight = window.matchMedia('(prefers-color-scheme: light)').matches;
            const systemTheme = isLight ? 'light' : 'dark';
            this.setTheme(systemTheme);
        }
    }

    setupListeners() {
        // Create theme toggle button if it doesn't exist
        this.createThemeToggle();
    }

    createThemeToggle() {
        // Check if toggle already exists
        if (document.getElementById('themeToggle')) {
            return;
        }

        // Create toggle button
        const toggle = document.createElement('button');
        toggle.id = 'themeToggle';
        toggle.className = 'theme-toggle';
        toggle.innerHTML = `
            <span class="theme-icon">
                <i class="icon-sun"></i>
                <i class="icon-moon"></i>
            </span>
            <span class="theme-text">Theme</span>
        `;
        
        toggle.addEventListener('click', () => this.toggleTheme());
        
        // Add to page (you might want to customize this based on your layout)
        const footer = document.querySelector('.copyright');
        if (footer) {
            footer.parentNode.insertBefore(toggle, footer.nextSibling);
        }
        
        // Add styles for the toggle
        this.addToggleStyles();
    }

    addToggleStyles() {
        if (!document.getElementById('theme-toggle-styles')) {
            const style = document.createElement('style');
            style.id = 'theme-toggle-styles';
            style.textContent = `
                .theme-toggle {
                    position: fixed;
                    bottom: 20px;
                    right: 20px;
                    background: var(--bg-card);
                    border: 1px solid var(--border-color);
                    border-radius: 50px;
                    padding: 8px 16px;
                    display: flex;
                    align-items: center;
                    gap: 8px;
                    color: var(--text-primary);
                    font-size: 12px;
                    cursor: pointer;
                    z-index: 1000;
                    transition: all 0.3s ease;
                    box-shadow: var(--shadow-md);
                    backdrop-filter: blur(10px);
                }
                
                .theme-toggle:hover {
                    transform: translateY(-2px);
                    box-shadow: var(--shadow-lg);
                    background: var(--bg-secondary);
                }
                
                .theme-icon {
                    position: relative;
                    width: 20px;
                    height: 20px;
                    display: flex;
                    align-items: center;
                    justify-content: center;
                }
                
                .theme-icon i {
                    position: absolute;
                    transition: all 0.3s ease;
                    font-size: 14px;
                }
                
                .theme-icon .icon-sun {
                    opacity: 0;
                }
                
                .theme-icon .icon-moon {
                    opacity: 1;
                }
                
                body.light-mode .theme-icon .icon-sun {
                    opacity: 1;
                }
                
                body.light-mode .theme-icon .icon-moon {
                    opacity: 0;
                }
                
                .theme-text {
                    font-weight: 500;
                }
                
                @media (max-width: 768px) {
                    .theme-toggle {
                        bottom: 10px;
                        right: 10px;
                        padding: 6px 12px;
                    }
                    
                    .theme-text {
                        display: none;
                    }
                }
            `;
            document.head.appendChild(style);
        }
    }

    dispatchThemeChange() {
        const event = new CustomEvent('themechange', {
            detail: {
                theme: this.theme,
                autoDetect: this.autoDetect
            }
        });
        document.dispatchEvent(event);
    }

    // Getters
    getCurrentTheme() {
        return this.theme;
    }

    isAutoDetectEnabled() {
        return this.autoDetect;
    }

    // Static method to get instance
    static getInstance() {
        if (!ThemeManager.instance) {
            ThemeManager.instance = new ThemeManager();
        }
        return ThemeManager.instance;
    }
}

// Add icon styles
if (!document.getElementById('theme-icons')) {
    const iconStyle = document.createElement('style');
    iconStyle.id = 'theme-icons';
    iconStyle.textContent = `
        .icon-sun, .icon-moon {
            display: inline-block;
            width: 1em;
            height: 1em;
            stroke-width: 0;
            stroke: currentColor;
            fill: currentColor;
        }
        
        .icon-sun {
            color: #ffb366;
        }
        
        .icon-moon {
            color: #6d727c;
        }
    `;
    document.head.appendChild(iconStyle);
}

// Initialize theme manager when DOM is loaded
document.addEventListener('DOMContentLoaded', () => {
    window.themeManager = ThemeManager.getInstance();
});

// Export for module systems
if (typeof module !== 'undefined' && module.exports) {
    module.exports = ThemeManager;
}