/**
 * LavaShell MAN - Authentication Script
 * Version: S/26x1 (LSkw/eUABU/MSx1)
 */

// Global Variables
let authToken = null;
let isAuthenticating = false;
let deviceInfo = {
    ip: '192.168.4.1',
    wifiStatus: 'disconnected',
    firmwareVersion: 'S/26x1'
};

// DOM Elements
const elements = {
    loginForm: document.getElementById('loginForm'),
    passwordInput: document.getElementById('password'),
    togglePassword: document.getElementById('togglePassword'),
    loginBtn: document.getElementById('loginBtn'),
    loading: document.getElementById('loading'),
    errorMessage: document.getElementById('errorMessage'),
    passwordStrength: document.getElementById('passwordStrength'),
    wifiStatus: document.getElementById('wifiStatus'),
    deviceIP: document.getElementById('deviceIP'),
    firmwareVersion: document.getElementById('firmwareVersion'),
    connectionStatus: document.getElementById('connectionStatus'),
    statusIndicator: document.querySelector('.status-indicator'),
    statusText: document.querySelector('.status-text'),
    forgotPassword: document.getElementById('forgotPassword'),
    passwordResetModal: document.getElementById('passwordResetModal'),
    closeModal: document.getElementById('closeModal'),
    cancelReset: document.getElementById('cancelReset'),
    confirmReset: document.getElementById('confirmReset'),
    b64Image: document.getElementById('b64Image'),
    logoImage: document.getElementById('logoImage')
};

// Password strength levels
const passwordStrengthLevels = {
    weak: { min: 0, max: 5, color: '#ff6666', text: 'Weak' },
    medium: { min: 6, max: 8, color: '#ffb366', text: 'Medium' },
    strong: { min: 9, max: Infinity, color: '#00d47e', text: 'Strong' }
};

/**
 * Initialize the authentication page
 */
function initAuthPage() {
    console.log('Initializing authentication page...');
    
    // Load saved data from localStorage
    loadSavedData();
    
    // Setup event listeners
    setupEventListeners();
    
    // Check device connection
    checkDeviceConnection();
    
    // Update UI with device info
    updateDeviceInfo();
    
    // Load base64 image if available
    loadBase64Image();
    
    // Auto-focus password input
    setTimeout(() => {
        elements.passwordInput.focus();
    }, 500);
    
    console.log('Authentication page initialized successfully');
}

/**
 * Load saved data from localStorage
 */
function loadSavedData() {
    try {
        // Load saved password (if remember me was checked)
        const savedPassword = localStorage.getItem('ls_saved_password');
        const rememberMe = localStorage.getItem('ls_remember_device') === 'true';
        
        if (rememberMe && savedPassword) {
            elements.passwordInput.value = savedPassword;
            document.getElementById('rememberMe').checked = true;
            updatePasswordStrength(savedPassword);
        }
        
        // Load device info
        const savedDeviceInfo = localStorage.getItem('ls_device_info');
        if (savedDeviceInfo) {
            deviceInfo = { ...deviceInfo, ...JSON.parse(savedDeviceInfo) };
        }
    } catch (error) {
        console.error('Error loading saved data:', error);
    }
}

/**
 * Setup all event listeners
 */
function setupEventListeners() {
    // Form submission
    elements.loginForm.addEventListener('submit', handleLogin);
    
    // Password visibility toggle
    elements.togglePassword.addEventListener('click', togglePasswordVisibility);
    
    // Password strength checking
    elements.passwordInput.addEventListener('input', handlePasswordInput);
    
    // Forgot password modal
    elements.forgotPassword.addEventListener('click', showPasswordResetModal);
    elements.closeModal.addEventListener('click', hidePasswordResetModal);
    elements.cancelReset.addEventListener('click', hidePasswordResetModal);
    elements.confirmReset.addEventListener('click', handlePasswordReset);
    
    // Close modal on background click
    elements.passwordResetModal.addEventListener('click', (e) => {
        if (e.target === elements.passwordResetModal) {
            hidePasswordResetModal();
        }
    });
    
    // Close modal on Escape key
    document.addEventListener('keydown', (e) => {
        if (e.key === 'Escape' && elements.passwordResetModal.classList.contains('active')) {
            hidePasswordResetModal();
        }
    });
    
    // Connection status updates
    window.addEventListener('online', updateConnectionStatus);
    window.addEventListener('offline', updateConnectionStatus);
}

/**
 * Handle login form submission
 */
async function handleLogin(e) {
    e.preventDefault();
    
    if (isAuthenticating) {
        return;
    }
    
    const password = elements.passwordInput.value.trim();
    
    if (!validatePassword(password)) {
        showError('Password must be at least 8 characters long');
        return;
    }
    
    // Start authentication process
    isAuthenticating = true;
    showLoading(true);
    hideError();
    
    try {
        // Save remember me preference
        const rememberMe = document.getElementById('rememberMe').checked;
        if (rememberMe) {
            localStorage.setItem('ls_saved_password', password);
            localStorage.setItem('ls_remember_device', 'true');
        } else {
            localStorage.removeItem('ls_saved_password');
            localStorage.removeItem('ls_remember_device');
        }
        
        // Attempt authentication
        const result = await authenticate(password);
        
        if (result.success) {
            // Save auth token
            authToken = result.token;
            localStorage.setItem('ls_auth_token', authToken);
            
            // Update connection status
            updateConnectionStatus(true);
            
            // Redirect to dashboard
            redirectToDashboard();
        } else {
            throw new Error(result.message || 'Authentication failed');
        }
    } catch (error) {
        console.error('Login error:', error);
        showError(error.message || 'Authentication failed. Please try again.');
        
        // Shake animation for wrong password
        elements.loginForm.classList.add('shake');
        setTimeout(() => {
            elements.loginForm.classList.remove('shake');
        }, 500);
    } finally {
        isAuthenticating = false;
        showLoading(false);
    }
}

/**
 * Authenticate with the device
 */
async function authenticate(password) {
    // Simulate API call delay
    await new Promise(resolve => setTimeout(resolve, 1500));
    
    // In a real implementation, this would be an actual API call
    // For now, we'll simulate authentication with a hardcoded password
    const validPassword = 'lava0000'; // Default password
    
    if (password === validPassword) {
        return {
            success: true,
            token: generateAuthToken(),
            message: 'Authentication successful'
        };
    }
    
    return {
        success: false,
        message: 'Invalid password'
    };
}

/**
 * Generate a mock auth token
 */
function generateAuthToken() {
    const timestamp = Date.now();
    const random = Math.random().toString(36).substr(2, 9);
    return btoa(`ls_token_${timestamp}_${random}`).replace(/=+$/, '');
}

/**
 * Toggle password visibility
 */
function togglePasswordVisibility() {
    const type = elements.passwordInput.getAttribute('type');
    const newType = type === 'password' ? 'text' : 'password';
    
    elements.passwordInput.setAttribute('type', newType);
    elements.togglePassword.innerHTML = newType === 'password' ? 
        '<i class="icon-eye"></i>' : 
        '<i class="icon-eye-closed"></i>';
    
    // Update icon style
    const icon = elements.togglePassword.querySelector('i');
    if (newType === 'text') {
        icon.style.color = 'var(--ericsson-blue)';
    } else {
        icon.style.color = '';
    }
}

/**
 * Handle password input for strength checking
 */
function handlePasswordInput(e) {
    const password = e.target.value;
    updatePasswordStrength(password);
}

/**
 * Update password strength indicator
 */
function updatePasswordStrength(password) {
    if (!password || password.length === 0) {
        elements.passwordStrength.classList.remove('visible');
        return;
    }
    
    elements.passwordStrength.classList.add('visible');
    
    // Calculate password strength
    let strength = 0;
    
    // Length check
    if (password.length >= 8) strength++;
    if (password.length >= 12) strength++;
    
    // Complexity checks
    if (/[A-Z]/.test(password)) strength++; // Uppercase
    if (/[a-z]/.test(password)) strength++; // Lowercase
    if (/[0-9]/.test(password)) strength++; // Numbers
    if (/[^A-Za-z0-9]/.test(password)) strength++; // Special characters
    
    // Determine strength level
    let level = 'weak';
    let levelText = 'Weak';
    
    if (strength >= 4) {
        level = 'strong';
        levelText = 'Strong';
    } else if (strength >= 2) {
        level = 'medium';
        levelText = 'Medium';
    }
    
    // Update UI
    elements.passwordStrength.setAttribute('data-strength', level);
    elements.passwordStrength.querySelector('.strength-text').textContent = levelText;
    
    // Animate strength bar
    const strengthBar = elements.passwordStrength.querySelector('.strength-bar::after');
    if (strengthBar) {
        strengthBar.style.width = level === 'weak' ? '33%' : 
                                 level === 'medium' ? '66%' : '100%';
    }
}

/**
 * Validate password
 */
function validatePassword(password) {
    return password.length >= 8;
}

/**
 * Check device connection
 */
async function checkDeviceConnection() {
    try {
        // Try to fetch device info
        const response = await fetch('/api/system/info', {
            method: 'GET',
            timeout: 3000
        }).catch(() => null);
        
        if (response && response.ok) {
            const data = await response.json();
            updateDeviceInfo(data);
            updateConnectionStatus(true);
        } else {
            updateConnectionStatus(false);
        }
    } catch (error) {
        updateConnectionStatus(false);
    }
}

/**
 * Update device information
 */
function updateDeviceInfo(data = null) {
    if (data) {
        deviceInfo = {
            ...deviceInfo,
            ip: data.network?.local_ip || deviceInfo.ip,
            wifiStatus: data.network?.rssi ? 'connected' : 'disconnected',
            firmwareVersion: data.firmware?.version || deviceInfo.firmwareVersion
        };
        
        // Save to localStorage
        localStorage.setItem('ls_device_info', JSON.stringify(deviceInfo));
    }
    
    // Update UI
    elements.wifiStatus.textContent = deviceInfo.wifiStatus === 'connected' ? 
        'Connected' : 'Disconnected';
    elements.deviceIP.textContent = deviceInfo.ip;
    elements.firmwareVersion.textContent = `FW: ${deviceInfo.firmwareVersion}`;
}

/**
 * Update connection status
 */
function updateConnectionStatus(connected = null) {
    if (connected === null) {
        connected = navigator.onLine;
    }
    
    const statusClass = connected ? 'connected' : 'disconnected';
    const statusText = connected ? 'Connected to device' : 'Device not found';
    
    elements.statusIndicator.className = `status-indicator ${statusClass}`;
    elements.statusText.textContent = statusText;
    
    // Update wifi status
    deviceInfo.wifiStatus = connected ? 'connected' : 'disconnected';
    elements.wifiStatus.textContent = connected ? 'Connected' : 'Disconnected';
    
    // Pulse animation for connection attempt
    if (!connected) {
        elements.statusIndicator.style.animation = 'pulse 1s infinite';
    } else {
        elements.statusIndicator.style.animation = 'none';
    }
}

/**
 * Show/hide loading animation
 */
function showLoading(show) {
    if (show) {
        elements.loading.classList.add('active');
        elements.loginBtn.disabled = true;
        elements.passwordInput.disabled = true;
        elements.togglePassword.disabled = true;
    } else {
        elements.loading.classList.remove('active');
        elements.loginBtn.disabled = false;
        elements.passwordInput.disabled = false;
        elements.togglePassword.disabled = false;
    }
}

/**
 * Show error message
 */
function showError(message) {
    elements.errorMessage.textContent = message;
    elements.errorMessage.style.display = 'block';
    
    // Auto-hide error after 5 seconds
    setTimeout(() => {
        hideError();
    }, 5000);
}

/**
 * Hide error message
 */
function hideError() {
    elements.errorMessage.style.display = 'none';
}

/**
 * Show password reset modal
 */
function showPasswordResetModal(e) {
    e.preventDefault();
    elements.passwordResetModal.classList.add('active');
    document.body.style.overflow = 'hidden';
}

/**
 * Hide password reset modal
 */
function hidePasswordResetModal() {
    elements.passwordResetModal.classList.remove('active');
    document.body.style.overflow = '';
}

/**
 * Handle password reset
 */
function handlePasswordReset() {
    // Show confirmation
    alert('Password reset initiated. The device will reboot with factory defaults.');
    
    // In a real implementation, this would send a reset command to the device
    console.log('Password reset requested');
    
    // Close modal
    hidePasswordResetModal();
    
    // Clear saved data
    localStorage.clear();
    
    // Reset form
    elements.loginForm.reset();
    elements.passwordStrength.classList.remove('visible');
    
    // Show success message
    showError('Device will reset to factory defaults. Please wait...');
}

/**
 * Load base64 image
 */
function loadBase64Image() {
    // Check for base64 image in localStorage
    const savedLogo = localStorage.getItem('ls_logo_base64');
    
    if (savedLogo) {
        displayBase64Image(savedLogo);
    } else {
        // Try to load from default location
        fetchLogoImage();
    }
}

/**
 * Display base64 image
 */
function displayBase64Image(base64String) {
    try {
        if (!base64String || base64String.trim() === '') {
            throw new Error('Empty base64 string');
        }
        
        // Validate base64 string
        if (!base64String.startsWith('data:image/')) {
            // Assume it's just the base64 data
            base64String = `data:image/png;base64,${base64String}`;
        }
        
        elements.logoImage.src = base64String;
        elements.logoImage.style.display = 'block';
        
        // Save to localStorage
        localStorage.setItem('ls_logo_base64', base64String);
        
        console.log('Base64 image loaded successfully');
    } catch (error) {
        console.error('Failed to load base64 image:', error);
        loadDefaultLogo();
    }
}

/**
 * Fetch logo image from server
 */
async function fetchLogoImage() {
    try {
        const response = await fetch('/api/logo', {
            method: 'GET',
            headers: {
                'Accept': 'image/*'
            }
        });
        
        if (response.ok) {
            const blob = await response.blob();
            const reader = new FileReader();
            
            reader.onloadend = function() {
                const base64data = reader.result;
                displayBase64Image(base64data);
            };
            
            reader.readAsDataURL(blob);
        } else {
            throw new Error('Logo not found');
        }
    } catch (error) {
        console.warn('Could not fetch logo:', error);
        loadDefaultLogo();
    }
}

/**
 * Load default logo
 */
function loadDefaultLogo() {
    // Create a default logo using SVG
    const defaultLogo = `
        <svg width="180" height="80" viewBox="0 0 180 80" xmlns="http://www.w3.org/2000/svg">
            <defs>
                <linearGradient id="gradient" x1="0%" y1="0%" x2="100%" y2="100%">
                    <stop offset="0%" stop-color="#6d727c" />
                    <stop offset="100%" stop-color="#8a7f8f" />
                </linearGradient>
            </defs>
            <rect width="180" height="80" rx="10" fill="url(#gradient)" opacity="0.8" />
            <text x="90" y="45" text-anchor="middle" fill="white" font-family="Inter, sans-serif" font-size="24" font-weight="300">
                LSkw
            </text>
            <text x="90" y="65" text-anchor="middle" fill="#b3d9ff" font-family="Inter, sans-serif" font-size="12" font-weight="400">
                eUABU MSx1
            </text>
        </svg>
    `;
    
    const svgBlob = new Blob([defaultLogo], { type: 'image/svg+xml' });
    const url = URL.createObjectURL(svgBlob);
    
    elements.logoImage.src = url;
    elements.logoImage.style.display = 'block';
    
    // Convert to base64 and save
    const img = new Image();
    img.onload = function() {
        const canvas = document.createElement('canvas');
        canvas.width = 180;
        canvas.height = 80;
        const ctx = canvas.getContext('2d');
        ctx.drawImage(img, 0, 0);
        const base64 = canvas.toDataURL('image/png');
        localStorage.setItem('ls_logo_base64', base64);
        URL.revokeObjectURL(url);
    };
    img.src = url;
}

/**
 * Redirect to dashboard
 */
function redirectToDashboard() {
    // Show success animation
    elements.loginForm.style.opacity = '0.5';
    elements.loginForm.style.transform = 'scale(0.95)';
    
    // Create success overlay
    const successOverlay = document.createElement('div');
    successOverlay.className = 'success-overlay';
    successOverlay.innerHTML = `
        <div class="success-icon">✓</div>
        <div class="success-text">Authentication Successful</div>
        <div class="success-subtext">Redirecting to dashboard...</div>
    `;
    
    document.querySelector('.login-container').appendChild(successOverlay);
    
    // Redirect after delay
    setTimeout(() => {
        window.location.href = '/dashboard';
    }, 1500);
}

/**
 * Add shake animation to form
 */
function addShakeAnimation() {
    const keyframes = [
        { transform: 'translateX(0)' },
        { transform: 'translateX(-10px)' },
        { transform: 'translateX(10px)' },
        { transform: 'translateX(-10px)' },
        { transform: 'translateX(10px)' },
        { transform: 'translateX(0)' }
    ];
    
    elements.loginForm.animate(keyframes, {
        duration: 500,
        iterations: 1
    });
}

/**
 * Add success overlay styles
 */
function addSuccessOverlayStyles() {
    if (!document.getElementById('success-styles')) {
        const style = document.createElement('style');
        style.id = 'success-styles';
        style.textContent = `
            .success-overlay {
                position: absolute;
                top: 0;
                left: 0;
                right: 0;
                bottom: 0;
                background: rgba(43, 42, 42, 0.95);
                display: flex;
                flex-direction: column;
                align-items: center;
                justify-content: center;
                border-radius: var(--border-radius-lg);
                z-index: 1000;
                animation: fadeIn 0.3s ease;
            }
            
            .success-icon {
                width: 60px;
                height: 60px;
                background: var(--success);
                border-radius: 50%;
                display: flex;
                align-items: center;
                justify-content: center;
                font-size: 30px;
                color: white;
                margin-bottom: 20px;
                animation: scaleIn 0.5s ease;
            }
            
            .success-text {
                color: var(--text-primary);
                font-size: 18px;
                font-weight: 600;
                margin-bottom: 10px;
                animation: slideUp 0.5s ease 0.2s both;
            }
            
            .success-subtext {
                color: var(--text-secondary);
                font-size: 14px;
                animation: slideUp 0.5s ease 0.4s both;
            }
            
            @keyframes scaleIn {
                from { transform: scale(0); }
                to { transform: scale(1); }
            }
            
            @keyframes slideUp {
                from {
                    opacity: 0;
                    transform: translateY(10px);
                }
                to {
                    opacity: 1;
                    transform: translateY(0);
                }
            }
        `;
        document.head.appendChild(style);
    }
}

// Add fetch timeout utility
if (!window.fetch.timeout) {
    window.fetch.timeout = function(ms, promise) {
        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => {
                reject(new Error('Request timeout'));
            }, ms);
            
            promise.then(
                value => {
                    clearTimeout(timer);
                    resolve(value);
                },
                error => {
                    clearTimeout(timer);
                    reject(error);
                }
            );
        });
    };
}

// Initialize the page when DOM is loaded
document.addEventListener('DOMContentLoaded', () => {
    // Add success overlay styles
    addSuccessOverlayStyles();
    
    // Initialize auth page
    initAuthPage();
    
    // Periodically check connection
    setInterval(checkDeviceConnection, 10000);
});

// Export functions for testing
if (typeof module !== 'undefined' && module.exports) {
    module.exports = {
        initAuthPage,
        authenticate,
        validatePassword,
        updatePasswordStrength
    };
}