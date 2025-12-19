// dashboard.js - مدیریت داشبورد اصلی
// رابط کاربری داشبورد Site Firmware

class TunnelDashboard {
    constructor() {
        this.config = {
            apiBaseUrl: window.location.origin,
            wsUrl: `ws://${window.location.host}/ws`,
            updateInterval: 5000, // 5 ثانیه
            reconnectInterval: 3000, // 3 ثانیه
            sessionTimeout: 30 * 60 * 1000 // 30 دقیقه
        };

        this.state = {
            authenticated: false,
            sessionId: null,
            connected: false,
            tunnelStatus: 'disconnected',
            unitType: 'BBU',
            lastUpdate: null,
            darkMode: true,
            autoRefresh: true,
            notifications: []
        };

        this.components = {
            websocket: null,
            charts: tunnelCharts,
            updateTimer: null,
            reconnectTimer: null,
            inactivityTimer: null
        };

        this.init();
    }

    async init() {
        console.log('TunnelDashboard initializing...');

        // بررسی وضعیت لاگین
        await this.checkAuthStatus();

        // راه‌اندازی اجزای رابط کاربری
        this.setupUI();
        
        // راه‌اندازی event listeners
        this.setupEventListeners();
        
        // راه‌اندازی نمودارها
        this.setupCharts();
        
        // راه‌اندازی WebSocket
        this.setupWebSocket();
        
        // شروع به‌روزرسانی خودکار
        this.startAutoRefresh();

        // جلوگیری از خروج تصادفی
        this.setupBeforeUnload();

        console.log('TunnelDashboard initialized');
    }

    // بررسی وضعیت احراز هویت
    async checkAuthStatus() {
        try {
            const response = await fetch('/api/auth/check', {
                method: 'GET',
                headers: this.getHeaders()
            });

            if (response.ok) {
                const data = await response.json();
                this.state.authenticated = data.authenticated;
                
                if (this.state.authenticated) {
                    this.state.sessionId = this.getSessionId();
                    this.showDashboard();
                } else {
                    this.redirectToLogin();
                }
            } else {
                this.redirectToLogin();
            }
        } catch (error) {
            console.error('Auth check failed:', error);
            this.redirectToLogin();
        }
    }

    // راه‌اندازی رابط کاربری
    setupUI() {
        // تنظیم تم تاریک/روشن
        this.state.darkMode = localStorage.getItem('darkMode') !== 'false';
        this.applyTheme(this.state.darkMode);

        // تنظیم auto-refresh
        this.state.autoRefresh = localStorage.getItem('autoRefresh') !== 'false';

        // راه‌اندازی عناصر UI
        this.setupSidebar();
        this.setupTabs();
        this.setupModals();
        this.setupNotifications();
    }

    // راه‌اندازی event listeners
    setupEventListeners() {
        // دکمه‌های ناوبری
        document.querySelectorAll('.nav-link').forEach(link => {
            link.addEventListener('click', (e) => {
                e.preventDefault();
                const tabId = link.getAttribute('data-tab');
                this.switchTab(tabId);
            });
        });

        // دکمه‌های action
        document.getElementById('btn-refresh')?.addEventListener('click', () => this.refreshData());
        document.getElementById('btn-reconnect')?.addEventListener('click', () => this.reconnectTunnel());
        document.getElementById('btn-disconnect')?.addEventListener('click', () => this.disconnectTunnel());
        document.getElementById('btn-reboot')?.addEventListener('click', () => this.rebootSystem());
        document.getElementById('btn-reset')?.addEventListener('click', () => this.resetSystem());
        document.getElementById('btn-backup')?.addEventListener('click', () => this.createBackup());
        document.getElementById('btn-restore')?.addEventListener('click', () => this.showRestoreModal());
        document.getElementById('btn-logs')?.addEventListener('click', () => this.showLogs());
        document.getElementById('btn-settings')?.addEventListener('click', () => this.showSettings());
        document.getElementById('btn-logout')?.addEventListener('click', () => this.logout());

        // انتخاب واحد
        document.getElementById('unit-select')?.addEventListener('change', (e) => {
            this.changeUnit(e.target.value);
        });

        // تغییر تم
        document.getElementById('theme-toggle')?.addEventListener('click', () => {
            this.toggleTheme();
        });

        // auto-refresh toggle
        document.getElementById('auto-refresh-toggle')?.addEventListener('change', (e) => {
            this.state.autoRefresh = e.target.checked;
            localStorage.setItem('autoRefresh', this.state.autoRefresh);
            
            if (this.state.autoRefresh) {
                this.startAutoRefresh();
            } else {
                this.stopAutoRefresh();
            }
        });

        // فرم‌ها
        document.getElementById('config-form')?.addEventListener('submit', (e) => {
            e.preventDefault();
            this.saveConfiguration();
        });

        // بستن modalها
        document.querySelectorAll('.modal-close, .modal-background').forEach(el => {
            el.addEventListener('click', () => {
                this.closeAllModals();
            });
        });

        // حذف notificationها
        document.addEventListener('click', (e) => {
            if (e.target.classList.contains('notification-delete')) {
                e.target.parentElement.remove();
            }
        });
    }

    // راه‌اندازی نمودارها
    setupCharts() {
        // ایجاد نمودارها
        this.components.charts.createTrafficChart('traffic-chart', 'ترافیک تونل');
        this.components.charts.createStatusChart('status-chart', 'وضعیت تونل');
        this.components.charts.createSignalChart('signal-chart', 'سیگنال WiFi');
        this.components.charts.createSystemChart('system-chart', 'مصرف سیستم');
        this.components.charts.createSpeedGauge('speed-gauge', 'سرعت تونل');

        // ایجاد عنصر مقدار برای گیج سرعت
        const gaugeCanvas = document.getElementById('speed-gauge');
        if (gaugeCanvas) {
            const gaugeValue = document.createElement('div');
            gaugeValue.id = 'speed-gauge-value';
            gaugeValue.className = 'gauge-value';
            gaugeValue.textContent = '0 KB/s';
            gaugeCanvas.parentElement.appendChild(gaugeValue);
        }
    }

    // راه‌اندازی WebSocket
    setupWebSocket() {
        this.components.websocket = new WebSocket(this.config.wsUrl);

        this.components.websocket.onopen = () => {
            console.log('WebSocket connected');
            this.state.connected = true;
            this.updateConnectionStatus(true);
            this.showNotification('اتصال WebSocket برقرار شد', 'success');
        };

        this.components.websocket.onclose = () => {
            console.log('WebSocket disconnected');
            this.state.connected = false;
            this.updateConnectionStatus(false);
            this.showNotification('اتصال WebSocket قطع شد', 'warning');
            
            // تلاش برای اتصال مجدد
            this.scheduleReconnect();
        };

        this.components.websocket.onerror = (error) => {
            console.error('WebSocket error:', error);
            this.showNotification('خطا در اتصال WebSocket', 'error');
        };

        this.components.websocket.onmessage = (event) => {
            this.handleWebSocketMessage(event.data);
        };
    }

    // مدیریت پیام‌های WebSocket
    handleWebSocketMessage(message) {
        try {
            const data = JSON.parse(message);
            
            switch (data.type) {
                case 'tunnel_status':
                    this.updateTunnelStatus(data.data);
                    break;
                case 'traffic_update':
                    this.updateTrafficData(data.data);
                    break;
                case 'system_metrics':
                    this.updateSystemMetrics(data.data);
                    break;
                case 'log_update':
                    this.updateLogs(data.data);
                    break;
                case 'notification':
                    this.showNotification(data.message, data.level);
                    break;
                default:
                    console.log('Unknown WebSocket message:', data);
            }
        } catch (error) {
            console.error('Failed to parse WebSocket message:', error);
        }
    }

    // به‌روزرسانی وضعیت تونل
    updateTunnelStatus(statusData) {
        this.state.tunnelStatus = statusData.status;
        
        // به‌روزرسانی UI
        const statusElement = document.getElementById('tunnel-status');
        if (statusElement) {
            statusElement.textContent = this.getStatusText(statusData.status);
            statusElement.className = `status-badge status-${statusData.status}`;
        }

        // به‌روزرسانی دکمه‌ها
        this.updateActionButtons(statusData.status);

        // به‌روزرسانی آمار
        this.updateStatsDisplay(statusData.stats);

        // به‌روزرسانی نمودار وضعیت
        if (statusData.sessions) {
            const active = statusData.sessions.active || 0;
            const inactive = statusData.sessions.inactive || 0;
            const error = statusData.sessions.error || 0;
            this.components.charts.updateStatusChart('status-chart', active, inactive, error);
        }
    }

    // به‌روزرسانی داده‌های ترافیک
    updateTrafficData(trafficData) {
        // به‌روزرسانی نمایش عددی
        const sentElement = document.getElementById('traffic-sent');
        const receivedElement = document.getElementById('traffic-received');
        
        if (sentElement) {
            sentElement.textContent = this.formatBytes(trafficData.bytes_sent);
        }
        if (receivedElement) {
            receivedElement.textContent = this.formatBytes(trafficData.bytes_received);
        }

        // به‌روزرسانی نمودار ترافیک
        this.components.charts.updateTrafficChart(
            'traffic-chart',
            trafficData.bytes_sent,
            trafficData.bytes_received
        );

        // به‌روزرسانی گیج سرعت
        if (trafficData.speed_kbps) {
            this.components.charts.updateSpeedGauge('speed-gauge', trafficData.speed_kbps, 1000);
        }
    }

    // به‌روزرسانی متریک‌های سیستم
    updateSystemMetrics(metrics) {
        // به‌روزرسانی نمایش عددی
        const cpuElement = document.getElementById('cpu-usage');
        const ramElement = document.getElementById('ram-usage');
        const heapElement = document.getElementById('heap-free');
        
        if (cpuElement) cpuElement.textContent = `${metrics.cpu_percent}%`;
        if (ramElement) ramElement.textContent = `${metrics.ram_percent}%`;
        if (heapElement) heapElement.textContent = this.formatBytes(metrics.heap_free);

        // به‌روزرسانی نمودار سیستم
        this.components.charts.updateSystemChart(
            'system-chart',
            metrics.cpu_percent,
            metrics.ram_percent
        );

        // به‌روزرسانی سیگنال WiFi
        if (metrics.wifi_rssi) {
            const rssiElement = document.getElementById('wifi-rssi');
            if (rssiElement) rssiElement.textContent = `${metrics.wifi_rssi} dBm`;
            
            this.components.charts.updateSignalChart('signal-chart', metrics.wifi_rssi);
        }
    }

    // به‌روزرسانی لاگ‌ها
    updateLogs(logData) {
        const logsContainer = document.getElementById('logs-container');
        if (!logsContainer) return;

        // محدود کردن تعداد لاگ‌ها
        const maxLogs = 50;
        
        logData.logs.forEach(log => {
            const logElement = this.createLogElement(log);
            logsContainer.insertBefore(logElement, logsContainer.firstChild);
            
            // حذف لاگ‌های قدیمی
            if (logsContainer.children.length > maxLogs) {
                logsContainer.removeChild(logsContainer.lastChild);
            }
        });

        // به‌روزرسانی شمارنده
        const logCountElement = document.getElementById('log-count');
        if (logCountElement) {
            logCountElement.textContent = `تعداد لاگ‌ها: ${logData.count}`;
        }
    }

    // ایجاد عنصر لاگ
    createLogElement(log) {
        const div = document.createElement('div');
        div.className = `log-entry log-${log.level.toLowerCase()}`;
        
        const time = new Date(log.timestamp).toLocaleTimeString();
        div.innerHTML = `
            <span class="log-time">[${time}]</span>
            <span class="log-level">[${log.level}]</span>
            <span class="log-source">[${log.source}]</span>
            <span class="log-message">${log.message}</span>
        `;
        
        return div;
    }

    // به روزرسانی آمار نمایش
    updateStatsDisplay(stats) {
        const elements = {
            'total-sessions': stats.total_sessions,
            'active-sessions': stats.active_sessions,
            'uptime': this.formatUptime(stats.connection_time),
            'total-errors': stats.total_errors,
            'reconnect-attempts': stats.reconnect_attempts
        };

        Object.entries(elements).forEach(([id, value]) => {
            const element = document.getElementById(id);
            if (element && value !== undefined) {
                element.textContent = value;
            }
        });
    }

    // به‌روزرسانی دکمه‌های action
    updateActionButtons(status) {
        const connectBtn = document.getElementById('btn-reconnect');
        const disconnectBtn = document.getElementById('btn-disconnect');
        
        if (!connectBtn || !disconnectBtn) return;

        switch (status) {
            case 'connected':
                connectBtn.disabled = true;
                disconnectBtn.disabled = false;
                break;
            case 'disconnected':
                connectBtn.disabled = false;
                disconnectBtn.disabled = true;
                break;
            case 'error':
                connectBtn.disabled = false;
                disconnectBtn.disabled = false;
                break;
            default:
                connectBtn.disabled = false;
                disconnectBtn.disabled = true;
        }
    }

    // به‌روزرسانی وضعیت اتصال
    updateConnectionStatus(connected) {
        const statusElement = document.getElementById('connection-status');
        if (statusElement) {
            statusElement.textContent = connected ? 'متصل' : 'قطع';
            statusElement.className = `status-badge status-${connected ? 'connected' : 'disconnected'}`;
        }
    }

    // شروع به‌روزرسانی خودکار
    startAutoRefresh() {
        if (this.components.updateTimer) {
            clearInterval(this.components.updateTimer);
        }
        
        this.components.updateTimer = setInterval(() => {
            this.refreshData();
        }, this.config.updateInterval);
        
        console.log('Auto-refresh started');
    }

    // توقف به‌روزرسانی خودکار
    stopAutoRefresh() {
        if (this.components.updateTimer) {
            clearInterval(this.components.updateTimer);
            this.components.updateTimer = null;
            console.log('Auto-refresh stopped');
        }
    }

    // بروزرسانی داده‌ها
    async refreshData() {
        try {
            // درخواست‌های موازی برای داده‌های مختلف
            const [statusRes, metricsRes, logsRes] = await Promise.all([
                fetch('/api/status', { headers: this.getHeaders() }),
                fetch('/api/metrics', { headers: this.getHeaders() }),
                fetch('/api/logs?limit=10', { headers: this.getHeaders() })
            ]);

            if (statusRes.ok) {
                const statusData = await statusRes.json();
                this.updateTunnelStatus(statusData.data);
            }

            if (metricsRes.ok) {
                const metricsData = await metricsRes.json();
                this.updateSystemMetrics(metricsData.data);
            }

            if (logsRes.ok) {
                const logsData = await logsRes.json();
                this.updateLogs(logsData.data);
            }

            this.state.lastUpdate = new Date();
            this.updateLastUpdateTime();

        } catch (error) {
            console.error('Failed to refresh data:', error);
            this.showNotification('خطا در به‌روزرسانی داده‌ها', 'error');
        }
    }

    // اتصال مجدد تونل
    async reconnectTunnel() {
        try {
            const response = await fetch('/api/tunnel/connect', {
                method: 'POST',
                headers: this.getHeaders()
            });

            if (response.ok) {
                this.showNotification('درخواست اتصال تونل ارسال شد', 'info');
                setTimeout(() => this.refreshData(), 2000);
            } else {
                throw new Error('Failed to reconnect');
            }
        } catch (error) {
            console.error('Reconnect failed:', error);
            this.showNotification('خطا در اتصال مجدد تونل', 'error');
        }
    }

    // قطع تونل
    async disconnectTunnel() {
        if (!confirm('آیا از قطع تونل اطمینان دارید؟')) return;

        try {
            const response = await fetch('/api/tunnel/disconnect', {
                method: 'POST',
                headers: this.getHeaders()
            });

            if (response.ok) {
                this.showNotification('تونل قطع شد', 'warning');
                setTimeout(() => this.refreshData(), 1000);
            } else {
                throw new Error('Failed to disconnect');
            }
        } catch (error) {
            console.error('Disconnect failed:', error);
            this.showNotification('خطا در قطع تونل', 'error');
        }
    }

    // تغییر واحد
    async changeUnit(unitType) {
        try {
            const response = await fetch('/api/unit/select', {
                method: 'POST',
                headers: this.getHeaders(),
                body: JSON.stringify({ unit: unitType })
            });

            if (response.ok) {
                this.state.unitType = unitType;
                this.showNotification(`واحد به ${unitType} تغییر یافت`, 'success');
                setTimeout(() => this.refreshData(), 1000);
            } else {
                throw new Error('Failed to change unit');
            }
        } catch (error) {
            console.error('Unit change failed:', error);
            this.showNotification('خطا در تغییر واحد', 'error');
        }
    }

    // ریبوت سیستم
    async rebootSystem() {
        if (!confirm('آیا از ریبوت سیستم اطمینان دارید؟ این عملیات چند ثانیه طول می‌کشد.')) return;

        try {
            const response = await fetch('/api/system/reboot', {
                method: 'POST',
                headers: this.getHeaders()
            });

            if (response.ok) {
                this.showNotification('سیستم در حال ریبوت است...', 'info');
                
                // منتظر ریبوت بمان
                setTimeout(() => {
                    window.location.reload();
                }, 5000);
            }
        } catch (error) {
            console.error('Reboot failed:', error);
            this.showNotification('خطا در ریبوت سیستم', 'error');
        }
    }

    // ریست سیستم
    async resetSystem() {
        if (!confirm('⚠️ هشدار: آیا از ریست سیستم به تنظیمات کارخانه اطمینان دارید؟ همه تنظیمات پاک خواهند شد.')) return;

        try {
            const response = await fetch('/api/system/reset', {
                method: 'POST',
                headers: this.getHeaders()
            });

            if (response.ok) {
                this.showNotification('سیستم در حال ریست شدن است...', 'warning');
                
                setTimeout(() => {
                    window.location.href = '/login';
                }, 5000);
            }
        } catch (error) {
            console.error('Reset failed:', error);
            this.showNotification('خطا در ریست سیستم', 'error');
        }
    }

    // ایجاد بکاپ
    async createBackup() {
        try {
            const response = await fetch('/api/backup', {
                headers: this.getHeaders()
            });

            if (response.ok) {
                const blob = await response.blob();
                const url = window.URL.createObjectURL(blob);
                const a = document.createElement('a');
                a.href = url;
                a.download = `backup_${new Date().toISOString().replace(/[:.]/g, '-')}.lskwsxql`;
                document.body.appendChild(a);
                a.click();
                document.body.removeChild(a);
                window.URL.revokeObjectURL(url);
                
                this.showNotification('بکاپ با موفقیت ایجاد شد', 'success');
            }
        } catch (error) {
            console.error('Backup failed:', error);
            this.showNotification('خطا در ایجاد بکاپ', 'error');
        }
    }

    // نمایش modal بازیابی
    showRestoreModal() {
        const modal = document.getElementById('restore-modal');
        if (modal) {
            modal.classList.add('is-active');
        }
    }

    // بازیابی از بکاپ
    async restoreBackup(file) {
        if (!file) return;

        const formData = new FormData();
        formData.append('backup', file);

        try {
            const response = await fetch('/api/restore', {
                method: 'POST',
                headers: {
                    'Authorization': `Bearer ${this.state.sessionId}`
                },
                body: formData
            });

            if (response.ok) {
                this.showNotification('بازیابی با موفقیت انجام شد', 'success');
                this.closeAllModals();
                setTimeout(() => {
                    window.location.reload();
                }, 2000);
            } else {
                throw new Error('Restore failed');
            }
        } catch (error) {
            console.error('Restore failed:', error);
            this.showNotification('خطا در بازیابی بکاپ', 'error');
        }
    }

    // نمایش لاگ‌ها
    showLogs() {
        this.switchTab('logs-tab');
        this.refreshData();
    }

    // نمایش تنظیمات
    showSettings() {
        this.switchTab('settings-tab');
        this.loadConfiguration();
    }

    // ذخیره تنظیمات
    async saveConfiguration() {
        const form = document.getElementById('config-form');
        if (!form) return;

        const formData = new FormData(form);
        const config = {};

        formData.forEach((value, key) => {
            config[key] = value;
        });

        try {
            const response = await fetch('/api/config', {
                method: 'POST',
                headers: this.getHeaders(),
                body: JSON.stringify({ config: config })
            });

            if (response.ok) {
                this.showNotification('تنظیمات با موفقیت ذخیره شد', 'success');
            } else {
                throw new Error('Failed to save config');
            }
        } catch (error) {
            console.error('Save config failed:', error);
            this.showNotification('خطا در ذخیره تنظیمات', 'error');
        }
    }

    // بارگذاری تنظیمات
    async loadConfiguration() {
        try {
            const response = await fetch('/api/config', {
                headers: this.getHeaders()
            });

            if (response.ok) {
                const data = await response.json();
                this.populateConfigForm(data.config);
            }
        } catch (error) {
            console.error('Load config failed:', error);
        }
    }

    // پر کردن فرم تنظیمات
    populateConfigForm(config) {
        const form = document.getElementById('config-form');
        if (!form) return;

        Object.entries(config).forEach(([key, value]) => {
            const input = form.querySelector(`[name="${key}"]`);
            if (input) {
                if (input.type === 'checkbox') {
                    input.checked = Boolean(value);
                } else {
                    input.value = value;
                }
            }
        });
    }

    // تغییر تب
    switchTab(tabId) {
        // مخفی کردن همه تب‌ها
        document.querySelectorAll('.tab-content').forEach(tab => {
            tab.classList.remove('is-active');
        });

        // غیرفعال کردن همه لینک‌ها
        document.querySelectorAll('.nav-link').forEach(link => {
            link.classList.remove('is-active');
        });

        // نمایش تب انتخاب شده
        const tabContent = document.getElementById(tabId);
        const tabLink = document.querySelector(`[data-tab="${tabId}"]`);
        
        if (tabContent) tabContent.classList.add('is-active');
        if (tabLink) tabLink.classList.add('is-active');

        // به‌روزرسانی داده‌های تب
        if (tabId === 'dashboard-tab') {
            this.refreshData();
        } else if (tabId === 'logs-tab') {
            this.loadLogs();
        }
    }

    // بارگذاری لاگ‌ها
    async loadLogs() {
        try {
            const response = await fetch('/api/logs?limit=100', {
                headers: this.getHeaders()
            });

            if (response.ok) {
                const data = await response.json();
                this.updateLogs(data.data);
            }
        } catch (error) {
            console.error('Load logs failed:', error);
        }
    }

    // تغییر تم
    toggleTheme() {
        this.state.darkMode = !this.state.darkMode;
        localStorage.setItem('darkMode', this.state.darkMode);
        this.applyTheme(this.state.darkMode);
        
        // به‌روزرسانی نمودارها
        this.components.charts.setTheme(this.state.darkMode);
        
        this.showNotification(
            this.state.darkMode ? 'تم تاریک فعال شد' : 'تم روشن فعال شد',
            'info'
        );
    }

    // اعمال تم
    applyTheme(isDark) {
        if (isDark) {
            document.documentElement.setAttribute('data-theme', 'dark');
            document.body.classList.add('dark-mode');
        } else {
            document.documentElement.setAttribute('data-theme', 'light');
            document.body.classList.remove('dark-mode');
        }
    }

    // نمایش داشبورد
    showDashboard() {
        document.getElementById('login-page')?.classList.add('hidden');
        document.getElementById('dashboard-page')?.classList.remove('hidden');
        this.switchTab('dashboard-tab');
    }

    // هدایت به صفحه لاگین
    redirectToLogin() {
        window.location.href = '/login';
    }

    // خروج از سیستم
    async logout() {
        try {
            await fetch('/api/logout', {
                method: 'POST',
                headers: this.getHeaders()
            });
        } catch (error) {
            console.error('Logout API call failed:', error);
        } finally {
            // پاک کردن session
            this.state.authenticated = false;
            this.state.sessionId = null;
            
            // هدایت به صفحه لاگین
            this.redirectToLogin();
        }
    }

    // نمایش notification
    showNotification(message, type = 'info') {
        const container = document.getElementById('notifications-container');
        if (!container) return;

        const notification = document.createElement('div');
        notification.className = `notification notification-${type}`;
        notification.innerHTML = `
            <button class="notification-delete">×</button>
            <div class="notification-content">${message}</div>
        `;

        container.appendChild(notification);

        // حذف خودکار پس از 5 ثانیه
        setTimeout(() => {
            if (notification.parentNode) {
                notification.remove();
            }
        }, 5000);

        // ذخیره در state
        this.state.notifications.push({
            message,
            type,
            timestamp: new Date()
        });
    }

    // دریافت هدرهای درخواست
    getHeaders() {
        const headers = {
            'Content-Type': 'application/json'
        };

        if (this.state.sessionId) {
            headers['Authorization'] = `Bearer ${this.state.sessionId}`;
        }

        return headers;
    }

    // دریافت sessionId از cookie
    getSessionId() {
        const cookies = document.cookie.split(';');
        for (let cookie of cookies) {
            const [name, value] = cookie.trim().split('=');
            if (name === 'session_id') {
                return value;
            }
        }
        return null;
    }

    // برنامه‌ریزی اتصال مجدد WebSocket
    scheduleReconnect() {
        if (this.components.reconnectTimer) {
            clearTimeout(this.components.reconnectTimer);
        }

        this.components.reconnectTimer = setTimeout(() => {
            this.setupWebSocket();
        }, this.config.reconnectInterval);
    }

    // راه‌اندازی sidebar
    setupSidebar() {
        const sidebarToggle = document.getElementById('sidebar-toggle');
        const sidebar = document.getElementById('sidebar');

        if (sidebarToggle && sidebar) {
            sidebarToggle.addEventListener('click', () => {
                sidebar.classList.toggle('collapsed');
            });
        }
    }

    // راه‌اندازی تب‌ها
    setupTabs() {
        // فعال‌سازی تب پیش‌فرض
        this.switchTab('dashboard-tab');
    }

    // راه‌اندازی modalها
    setupModals() {
        // modalهای از قبل در HTML تعریف شده‌اند
    }

    // بستن همه modalها
    closeAllModals() {
        document.querySelectorAll('.modal').forEach(modal => {
            modal.classList.remove('is-active');
        });
    }

    // راه‌اندازی سیستم notification
    setupNotifications() {
        // container از قبل در HTML وجود دارد
    }

    // راه‌اندازی جلوگیری از خروج تصادفی
    setupBeforeUnload() {
        window.addEventListener('beforeunload', (e) => {
            if (this.state.tunnelStatus === 'connected') {
                e.preventDefault();
                e.returnValue = 'تونل هنوز فعال است. آیا مطمئن هستید که می‌خواهید خارج شوید؟';
            }
        });
    }

    // به‌روزرسانی زمان آخرین به‌روزرسانی
    updateLastUpdateTime() {
        const element = document.getElementById('last-update-time');
        if (element && this.state.lastUpdate) {
            const timeString = this.state.lastUpdate.toLocaleTimeString();
            element.textContent = `آخرین به‌روزرسانی: ${timeString}`;
        }
    }

    // متدهای کمکی
    getStatusText(status) {
        const statusMap = {
            'connected': 'متصل',
            'disconnected': 'قطع',
            'connecting': 'در حال اتصال',
            'error': 'خطا',
            'reconnecting': 'در حال اتصال مجدد'
        };
        return statusMap[status] || status;
    }

    formatBytes(bytes) {
        if (bytes === 0) return '0 B';
        const k = 1024;
        const sizes = ['B', 'KB', 'MB', 'GB'];
        const i = Math.floor(Math.log(bytes) / Math.log(k));
        return parseFloat((bytes / Math.pow(k, i)).toFixed(2)) + ' ' + sizes[i];
    }

    formatUptime(ms) {
        const seconds = Math.floor(ms / 1000);
        const days = Math.floor(seconds / 86400);
        const hours = Math.floor((seconds % 86400) / 3600);
        const minutes = Math.floor((seconds % 3600) / 60);
        const secs = seconds % 60;

        if (days > 0) return `${days}d ${hours}h`;
        if (hours > 0) return `${hours}h ${minutes}m`;
        if (minutes > 0) return `${minutes}m ${secs}s`;
        return `${secs}s`;
    }
}

// راه‌اندازی داشبورد وقتی DOM آماده شد
document.addEventListener('DOMContentLoaded', () => {
    window.tunnelDashboard = new TunnelDashboard();
});

// توابع کمکی عمومی
function formatDate(date) {
    return new Date(date).toLocaleString('fa-IR');
}

function debounce(func, wait) {
    let timeout;
    return function executedFunction(...args) {
        const later = () => {
            clearTimeout(timeout);
            func(...args);
        };
        clearTimeout(timeout);
        timeout = setTimeout(later, wait);
    };
}

function throttle(func, limit) {
    let inThrottle;
    return function() {
        const args = arguments;
        const context = this;
        if (!inThrottle) {
            func.apply(context, args);
            inThrottle = true;
            setTimeout(() => inThrottle = false, limit);
        }
    };
}

// Export برای تست
if (typeof module !== 'undefined' && module.exports) {
    module.exports = {
        TunnelDashboard,
        formatDate,
        debounce,
        throttle
    };
}