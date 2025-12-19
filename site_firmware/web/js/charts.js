// charts.js - مدیریت نمودارهای داشبورد
// استفاده از Chart.js برای نمایش نمودارها

class TunnelCharts {
    constructor() {
        this.charts = {};
        this.colors = {
            primary: '#6d727c', // آبی اریکسون
            secondary: '#8a7f8f', // بنفش خاکستری
            success: '#00d47e',
            warning: '#ffb366',
            error: '#ff6666',
            info: '#b3d9ff',
            dark: '#252729',
            light: '#e6f2ff'
        };

        this.init();
    }

    init() {
        console.log('TunnelCharts initialized');
    }

    // ایجاد نمودار خطی برای ترافیک
    createTrafficChart(canvasId, title = 'ترافیک تونل') {
        const ctx = document.getElementById(canvasId).getContext('2d');
        
        this.charts[canvasId] = new Chart(ctx, {
            type: 'line',
            data: {
                labels: Array(20).fill(''),
                datasets: [{
                    label: 'ارسال (KB)',
                    data: Array(20).fill(0),
                    borderColor: this.colors.success,
                    backgroundColor: this.hexToRgba(this.colors.success, 0.1),
                    borderWidth: 2,
                    fill: true,
                    tension: 0.4
                }, {
                    label: 'دریافت (KB)',
                    data: Array(20).fill(0),
                    borderColor: this.colors.info,
                    backgroundColor: this.hexToRgba(this.colors.info, 0.1),
                    borderWidth: 2,
                    fill: true,
                    tension: 0.4
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                plugins: {
                    title: {
                        display: true,
                        text: title,
                        color: '#ffffff',
                        font: {
                            size: 14,
                            family: 'Segoe UI'
                        }
                    },
                    legend: {
                        labels: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            }
                        }
                    },
                    tooltip: {
                        mode: 'index',
                        intersect: false,
                        backgroundColor: 'rgba(43, 42, 42, 0.9)',
                        titleColor: '#ffffff',
                        bodyColor: '#b3d9ff',
                        borderColor: '#6d727c',
                        borderWidth: 1
                    }
                },
                scales: {
                    x: {
                        grid: {
                            color: 'rgba(109, 114, 124, 0.2)',
                            borderColor: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff'
                        }
                    },
                    y: {
                        beginAtZero: true,
                        grid: {
                            color: 'rgba(109, 114, 124, 0.2)',
                            borderColor: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff',
                            callback: function(value) {
                                return value + ' KB';
                            }
                        }
                    }
                },
                interaction: {
                    intersect: false,
                    mode: 'nearest'
                },
                animation: {
                    duration: 750,
                    easing: 'easeOutQuart'
                }
            }
        });

        return this.charts[canvasId];
    }

    // ایجاد نمودار دایره‌ای برای وضعیت
    createStatusChart(canvasId, title = 'وضعیت تونل') {
        const ctx = document.getElementById(canvasId).getContext('2d');
        
        this.charts[canvasId] = new Chart(ctx, {
            type: 'doughnut',
            data: {
                labels: ['فعال', 'غیرفعال', 'خطا'],
                datasets: [{
                    data: [70, 20, 10],
                    backgroundColor: [
                        this.colors.success,
                        this.colors.warning,
                        this.colors.error
                    ],
                    borderColor: [
                        this.hexToRgba(this.colors.success, 0.8),
                        this.hexToRgba(this.colors.warning, 0.8),
                        this.hexToRgba(this.colors.error, 0.8)
                    ],
                    borderWidth: 2,
                    hoverOffset: 15
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                plugins: {
                    title: {
                        display: true,
                        text: title,
                        color: '#ffffff',
                        font: {
                            size: 14,
                            family: 'Segoe UI'
                        }
                    },
                    legend: {
                        position: 'bottom',
                        labels: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI',
                                size: 12
                            },
                            padding: 20
                        }
                    },
                    tooltip: {
                        backgroundColor: 'rgba(43, 42, 42, 0.9)',
                        titleColor: '#ffffff',
                        bodyColor: '#b3d9ff',
                        borderColor: '#6d727c',
                        borderWidth: 1,
                        callbacks: {
                            label: function(context) {
                                const label = context.label || '';
                                const value = context.parsed || 0;
                                const total = context.dataset.data.reduce((a, b) => a + b, 0);
                                const percentage = Math.round((value / total) * 100);
                                return `${label}: ${percentage}%`;
                            }
                        }
                    }
                },
                cutout: '70%',
                animation: {
                    animateScale: true,
                    animateRotate: true,
                    duration: 1000,
                    easing: 'easeOutQuart'
                }
            }
        });

        return this.charts[canvasId];
    }

    // ایجاد نمودار میله‌ای برای سیگنال
    createSignalChart(canvasId, title = 'سیگنال WiFi') {
        const ctx = document.getElementById(canvasId).getContext('2d');
        
        this.charts[canvasId] = new Chart(ctx, {
            type: 'bar',
            data: {
                labels: ['-90', '-80', '-70', '-60', '-50', '-40', '-30'],
                datasets: [{
                    label: 'dBm',
                    data: [10, 20, 35, 50, 65, 80, 95],
                    backgroundColor: [
                        this.hexToRgba(this.colors.error, 0.7),
                        this.hexToRgba(this.colors.warning, 0.7),
                        this.hexToRgba(this.colors.warning, 0.7),
                        this.hexToRgba(this.colors.success, 0.7),
                        this.hexToRgba(this.colors.success, 0.7),
                        this.hexToRgba(this.colors.success, 0.7),
                        this.hexToRgba(this.colors.success, 0.7)
                    ],
                    borderColor: [
                        this.colors.error,
                        this.colors.warning,
                        this.colors.warning,
                        this.colors.success,
                        this.colors.success,
                        this.colors.success,
                        this.colors.success
                    ],
                    borderWidth: 1,
                    borderRadius: 5,
                    borderSkipped: false
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                plugins: {
                    title: {
                        display: true,
                        text: title,
                        color: '#ffffff',
                        font: {
                            size: 14,
                            family: 'Segoe UI'
                        }
                    },
                    legend: {
                        display: false
                    },
                    tooltip: {
                        backgroundColor: 'rgba(43, 42, 42, 0.9)',
                        titleColor: '#ffffff',
                        bodyColor: '#b3d9ff',
                        borderColor: '#6d727c',
                        borderWidth: 1,
                        callbacks: {
                            label: function(context) {
                                return `سیگنال: ${context.label} dBm`;
                            }
                        }
                    }
                },
                scales: {
                    x: {
                        grid: {
                            display: false,
                            color: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            }
                        }
                    },
                    y: {
                        beginAtZero: true,
                        max: 100,
                        grid: {
                            color: 'rgba(109, 114, 124, 0.2)',
                            borderColor: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            },
                            callback: function(value) {
                                return value + '%';
                            }
                        }
                    }
                },
                animation: {
                    duration: 1000,
                    easing: 'easeOutQuart'
                }
            }
        });

        return this.charts[canvasId];
    }

    // ایجاد نمودار خطی برای CPU و RAM
    createSystemChart(canvasId, title = 'مصرف سیستم') {
        const ctx = document.getElementById(canvasId).getContext('2d');
        
        this.charts[canvasId] = new Chart(ctx, {
            type: 'line',
            data: {
                labels: Array(15).fill(''),
                datasets: [{
                    label: 'CPU %',
                    data: Array(15).fill(0),
                    borderColor: this.colors.primary,
                    backgroundColor: this.hexToRgba(this.colors.primary, 0.1),
                    borderWidth: 2,
                    fill: true,
                    tension: 0.4,
                    pointRadius: 3,
                    pointHoverRadius: 6
                }, {
                    label: 'RAM %',
                    data: Array(15).fill(0),
                    borderColor: this.colors.secondary,
                    backgroundColor: this.hexToRgba(this.colors.secondary, 0.1),
                    borderWidth: 2,
                    fill: true,
                    tension: 0.4,
                    pointRadius: 3,
                    pointHoverRadius: 6
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                plugins: {
                    title: {
                        display: true,
                        text: title,
                        color: '#ffffff',
                        font: {
                            size: 14,
                            family: 'Segoe UI'
                        }
                    },
                    legend: {
                        labels: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            }
                        }
                    },
                    tooltip: {
                        mode: 'index',
                        intersect: false,
                        backgroundColor: 'rgba(43, 42, 42, 0.9)',
                        titleColor: '#ffffff',
                        bodyColor: '#b3d9ff',
                        borderColor: '#6d727c',
                        borderWidth: 1
                    }
                },
                scales: {
                    x: {
                        grid: {
                            color: 'rgba(109, 114, 124, 0.2)',
                            borderColor: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            }
                        }
                    },
                    y: {
                        beginAtZero: true,
                        max: 100,
                        grid: {
                            color: 'rgba(109, 114, 124, 0.2)',
                            borderColor: 'rgba(109, 114, 124, 0.2)'
                        },
                        ticks: {
                            color: '#b3d9ff',
                            font: {
                                family: 'Segoe UI'
                            },
                            callback: function(value) {
                                return value + '%';
                            }
                        }
                    }
                },
                interaction: {
                    intersect: false,
                    mode: 'nearest'
                },
                animation: {
                    duration: 750,
                    easing: 'easeOutQuart'
                }
            }
        });

        return this.charts[canvasId];
    }

    // ایجاد نمودار گِیج برای سرعت
    createSpeedGauge(canvasId, title = 'سرعت تونل') {
        const ctx = document.getElementById(canvasId).getContext('2d');
        
        // گِیج با استفاده از نمودار doughnut سفارشی
        this.charts[canvasId] = new Chart(ctx, {
            type: 'doughnut',
            data: {
                datasets: [{
                    data: [75, 25], // مقدار فعلی و باقی‌مانده
                    backgroundColor: [
                        this.getSpeedColor(75), // رنگ براساس مقدار
                        'rgba(109, 114, 124, 0.1)' // رنگ پس‌زمینه
                    ],
                    borderWidth: 0,
                    circumference: 270, // 270 درجه (سه‌چهارم دایره)
                    rotation: 225, // شروع از چپ
                    borderRadius: 10,
                    hover: { borderWidth: 0 }
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                plugins: {
                    title: {
                        display: true,
                        text: title,
                        color: '#ffffff',
                        font: {
                            size: 14,
                            family: 'Segoe UI'
                        },
                        padding: {
                            bottom: 20
                        }
                    },
                    legend: {
                        display: false
                    },
                    tooltip: {
                        enabled: false
                    },
                    // پلاگین سفارشی برای نمایش مقدار در وسط
                    datalabels: {
                        display: false
                    }
                },
                cutout: '85%',
                animation: {
                    animateScale: true,
                    animateRotate: true,
                    duration: 1000,
                    easing: 'easeOutQuart'
                }
            }
        });

        return this.charts[canvasId];
    }

    // به‌روزرسانی نمودار ترافیک
    updateTrafficChart(canvasId, sentData, receivedData) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        // تبدیل بایت به کیلوبایت
        const sentKB = Math.round(sentData / 1024);
        const receivedKB = Math.round(receivedData / 1024);

        // افزودن داده‌های جدید
        chart.data.datasets[0].data.push(sentKB);
        chart.data.datasets[1].data.push(receivedKB);

        // حفظ تعداد نقاط ثابت
        if (chart.data.datasets[0].data.length > 20) {
            chart.data.datasets[0].data.shift();
            chart.data.datasets[1].data.shift();
        }

        // به‌روزرسانی برچسب‌ها
        const now = new Date();
        const timeString = now.getHours().toString().padStart(2, '0') + ':' + 
                          now.getMinutes().toString().padStart(2, '0') + ':' + 
                          now.getSeconds().toString().padStart(2, '0');
        
        chart.data.labels.push(timeString);
        if (chart.data.labels.length > 20) {
            chart.data.labels.shift();
        }

        chart.update('quiet');
    }

    // به‌روزرسانی نمودار وضعیت
    updateStatusChart(canvasId, active, inactive, error) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        chart.data.datasets[0].data = [active, inactive, error];
        chart.update();
    }

    // به‌روزرسانی نمودار سیگنال
    updateSignalChart(canvasId, rssi) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        // تبدیل RSSI به مقدار 0-100
        let signalStrength = 0;
        if (rssi >= -30) signalStrength = 100;
        else if (rssi >= -40) signalStrength = 90;
        else if (rssi >= -50) signalStrength = 80;
        else if (rssi >= -60) signalStrength = 65;
        else if (rssi >= -70) signalStrength = 50;
        else if (rssi >= -80) signalStrength = 35;
        else if (rssi >= -90) signalStrength = 20;
        else signalStrength = 10;

        // به‌روزرسانی داده‌ها
        const dataIndex = Math.abs(Math.floor(rssi / 10)) - 3;
        if (dataIndex >= 0 && dataIndex < chart.data.datasets[0].data.length) {
            chart.data.datasets[0].data[dataIndex] = signalStrength;
            chart.update('quiet');
        }
    }

    // به‌روزرسانی نمودار سیستم
    updateSystemChart(canvasId, cpuUsage, ramUsage) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        // افزودن داده‌های جدید
        chart.data.datasets[0].data.push(cpuUsage);
        chart.data.datasets[1].data.push(ramUsage);

        // حفظ تعداد نقاط ثابت
        if (chart.data.datasets[0].data.length > 15) {
            chart.data.datasets[0].data.shift();
            chart.data.datasets[1].data.shift();
        }

        // به‌روزرسانی برچسب‌ها
        const now = new Date();
        const timeString = now.getMinutes().toString().padStart(2, '0') + ':' + 
                          now.getSeconds().toString().padStart(2, '0');
        
        chart.data.labels.push(timeString);
        if (chart.data.labels.length > 15) {
            chart.data.labels.shift();
        }

        chart.update('quiet');
    }

    // به‌روزرسانی گیج سرعت
    updateSpeedGauge(canvasId, speed, maxSpeed = 100) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        const percentage = Math.min(Math.round((speed / maxSpeed) * 100), 100);
        
        chart.data.datasets[0].data = [percentage, 100 - percentage];
        chart.data.datasets[0].backgroundColor[0] = this.getSpeedColor(percentage);
        
        chart.update();

        // به‌روزرسانی متن وسط (اگر عنصر متن وجود دارد)
        const gaugeText = document.getElementById(canvasId + '-value');
        if (gaugeText) {
            gaugeText.textContent = speed + ' KB/s';
        }
    }

    // دریافت رنگ براساس سرعت
    getSpeedColor(speed) {
        if (speed >= 80) return this.colors.success;
        if (speed >= 50) return this.colors.warning;
        return this.colors.error;
    }

    // تبدیل هگز به RGBA
    hexToRgba(hex, alpha = 1) {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        
        return `rgba(${r}, ${g}, ${b}, ${alpha})`;
    }

    // تنظیم تم تاریک/روشن
    setTheme(isDark) {
        const textColor = isDark ? '#ffffff' : '#000000';
        const gridColor = isDark ? 'rgba(109, 114, 124, 0.2)' : 'rgba(0, 0, 0, 0.1)';
        const bgColor = isDark ? 'rgba(43, 42, 42, 0.9)' : 'rgba(255, 255, 255, 0.9)';

        // به‌روزرسانی همه نمودارها
        Object.values(this.charts).forEach(chart => {
            if (chart.options.plugins.title) {
                chart.options.plugins.title.color = textColor;
            }
            
            if (chart.options.plugins.legend && chart.options.plugins.legend.labels) {
                chart.options.plugins.legend.labels.color = textColor;
            }
            
            if (chart.options.plugins.tooltip) {
                chart.options.plugins.tooltip.backgroundColor = bgColor;
                chart.options.plugins.tooltip.titleColor = textColor;
                chart.options.plugins.tooltip.bodyColor = textColor;
            }
            
            if (chart.options.scales) {
                Object.values(chart.options.scales).forEach(scale => {
                    if (scale.grid) {
                        scale.grid.color = gridColor;
                        scale.grid.borderColor = gridColor;
                    }
                    if (scale.ticks) {
                        scale.ticks.color = textColor;
                    }
                });
            }
            
            chart.update();
        });
    }

    // پاک کردن همه نمودارها
    destroyAll() {
        Object.values(this.charts).forEach(chart => {
            chart.destroy();
        });
        this.charts = {};
    }

    // ریست نمودارها
    resetChart(canvasId) {
        const chart = this.charts[canvasId];
        if (!chart) return;

        if (chart.data.datasets) {
            chart.data.datasets.forEach(dataset => {
                dataset.data = Array(dataset.data.length).fill(0);
            });
        }
        
        if (chart.data.labels) {
            chart.data.labels = Array(chart.data.labels.length).fill('');
        }
        
        chart.update();
    }

    // دانلود نمودار به عنوان تصویر
    downloadChart(canvasId, filename = 'chart.png') {
        const chart = this.charts[canvasId];
        if (!chart) return;

        const link = document.createElement('a');
        link.download = filename;
        link.href = chart.toBase64Image();
        link.click();
    }

    // ایجاد گزارش از نمودارها
    generateReport() {
        const report = {
            timestamp: new Date().toISOString(),
            charts: {}
        };

        Object.entries(this.charts).forEach(([id, chart]) => {
            report.charts[id] = {
                type: chart.config.type,
                data: chart.data,
                options: chart.options
            };
        });

        return report;
    }
}

// ایجاد نمونه جهانی
const tunnelCharts = new TunnelCharts();