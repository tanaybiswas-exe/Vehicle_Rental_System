const I18N = {
    en: {
        signIn: 'Sign In',
        register: 'Register',
        welcomeBack: 'Welcome back',
        signInSub: 'Sign in to book rides or open the operations dashboard.',
        email: 'Email',
        password: 'Password',
        continueBtn: 'Continue',
        createAccount: 'Create account',
        regSub: '6+ chars with letter, number & symbol.',
        fullName: 'Full Name',
        phone: 'Phone',
        secQ: 'Security Question',
        secA: 'Answer',
        signOut: 'Sign Out',
        fleet: 'Fleet',
        myRentals: 'My Rentals',
        profile: 'Profile',
        overview: 'Overview',
        vehicles: 'Vehicles',
        customers: 'Customers',
        addVehicle: 'Add Vehicle',
        allBookings: 'All Bookings',
        auditLog: 'Audit Log',
        availVehicles: 'Available Vehicles',
        activeBookings: 'Active Bookings',
        totalTrips: 'Total Trips',
        totalRevenue: 'Total Revenue',
        activeRentals: 'Active Rentals',
        totalFleet: 'Total Fleet',
        book: 'Book',
        receipt: 'Receipt',
        extend: 'Extend',
        returnBtn: 'Return',
        cancelBtn: 'Cancel',
        rateBtn: 'Rate Trip',
        editBtn: 'Edit',
        deleteBtn: 'Delete'
    },
    bn: {
        signIn: 'লগইন',
        register: 'রেজিস্টার',
        welcomeBack: 'স্বাগতম',
        signInSub: 'রাইড বুক করতে বা অ্যাডমিন প্যানেল খুলতে লগইন করুন।',
        email: 'ইমেইল',
        password: 'পাসওয়ার্ড',
        continueBtn: 'এগিয়ে যান',
        createAccount: 'অ্যাকাউন্ট তৈরি করুন',
        regSub: 'কমপক্ষে ৬ অক্ষর: অক্ষর, সংখ্যা ও বিশেষ চিহ্ন থাকতে হবে।',
        fullName: 'পুরো নাম',
        phone: 'ফোন নম্বর',
        secQ: 'নিরাপত্তা প্রশ্ন',
        secA: 'উত্তর',
        signOut: 'লগআউট',
        fleet: 'ফ্লিট',
        myRentals: 'আমার বুকিং',
        profile: 'প্রোফাইল',
        overview: 'ওভারভিউ',
        vehicles: 'গাড়ি সমূহ',
        customers: 'কাস্টমার',
        addVehicle: 'গাড়ি যোগ করুন',
        allBookings: 'সব বুকিং',
        auditLog: 'অডিট লগ',
        availVehicles: 'উপলব্ধ গাড়ি',
        activeBookings: 'সক্রিয় বুকিং',
        totalTrips: 'মোট ট্রিপ',
        totalRevenue: 'মোট আয়',
        activeRentals: 'সক্রিয় রেন্টাল',
        totalFleet: 'মোট ফ্লিট',
        book: 'বুক করুন',
        receipt: 'রসিদ',
        extend: 'বাড়ান',
        returnBtn: 'ফেরত দিন',
        cancelBtn: 'বাতিল',
        rateBtn: 'রেটিং দিন',
        editBtn: 'এডিট',
        deleteBtn: 'ডিলিট'
    }
};

const DEFAULT_PHOTOS = {
    Sedan: [
        'https://images.unsplash.com/photo-1549317661-bd32c8ce0db2?auto=format&fit=crop&w=900&q=75',
        'https://images.unsplash.com/photo-1550355291-bbee04a92027?auto=format&fit=crop&w=900&q=75'
    ],
    SUV: [
        'https://images.unsplash.com/photo-1519641471654-76ce0107ad1b?auto=format&fit=crop&w=900&q=75',
        'https://images.unsplash.com/photo-1533473359331-0135ef1b58bf?auto=format&fit=crop&w=900&q=75'
    ],
    Bike: [
        'https://images.unsplash.com/photo-1558981403-c5f9899a28bc?auto=format&fit=crop&w=900&q=75',
        'https://images.unsplash.com/photo-1568772585407-9361bd9bf3a8?auto=format&fit=crop&w=900&q=75'
    ]
};

const SECURITY_QUESTION_SUGGESTIONS = [
    'What was your first school?',
    'What is your favorite city?',
    "What is your pet's name?"
];

const DRIVER_DAILY_RATE = 800;
const PICKUP_LOCATIONS = ['Ashulia', 'Dhanmondi', 'Uttara', 'Gulshan', 'Airport'];
const MAX_TOTAL_PHOTO_BYTES = 260 * 1024;
const SESSION_KEY = 'chakago_session_v1';

const state = {
    theme: localStorage.getItem('dc_theme') || 'light',
    lang: localStorage.getItem('dc_lang') || 'en',
    authTab: 'login',
    user: null,
    isAdmin: false,
    userTab: 'fleet',
    adminTab: 'analytics',
    vehicles: [],
    cardSlide: {},
    draftPhotos: [],
    userRentals: [],
    allRentals: [],
    category: 'All',
    search: '',
    sort: 'default',
    adminBookingQuery: '',
    adminBookingStatus: 'All',
    adminLogQuery: '',
    lockoutQuestion: '',
    booking: null,
    confirmCallback: null
};

document.body.setAttribute('data-theme', state.theme);

document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
        const overlay = document.getElementById('modalOverlay');
        if (overlay && !overlay.classList.contains('hidden')) {
            closeModal();
        }
    }
});

function saveSession() {
    try {
        if (state.isAdmin) {
            sessionStorage.setItem(SESSION_KEY, JSON.stringify({ isAdmin: true, adminTab: state.adminTab }));
        } else if (state.user) {
            sessionStorage.setItem(SESSION_KEY, JSON.stringify({ isAdmin: false, user: state.user, userTab: state.userTab }));
        } else {
            sessionStorage.removeItem(SESSION_KEY);
        }
    } catch {}
}

function restoreSession() {
    try {
        const raw = sessionStorage.getItem(SESSION_KEY);
        if (!raw) return false;
        const s = JSON.parse(raw);
        if (s.isAdmin) {
            state.isAdmin = true;
            state.user = null;
            state.adminTab = s.adminTab || 'analytics';
            return true;
        }
        if (s.user && s.user.email) {
            state.user = s.user;
            state.isAdmin = false;
            state.userTab = s.userTab || 'fleet';
            return true;
        }
    } catch {}
    return false;
}

function t(key) {
    return (I18N[state.lang] && I18N[state.lang][key]) || I18N.en[key] || key;
}

function isOk(res) {
    return Boolean(res && (res.success === true || res.status === 'success'));
}

function toast(msg, type = 'ok') {
    const el = document.getElementById('toast');
    el.textContent = msg;
    el.className = `toast show ${type === 'error' ? 'error' : ''}`;
    clearTimeout(toast._t);
    toast._t = setTimeout(() => el.classList.remove('show'), 3600);
}

function togglePasswordVisibility(inputId, btn) {
    const inp = document.getElementById(inputId);
    if (!inp) return;
    if (inp.type === 'password') {
        inp.type = 'text';
        if (btn) btn.textContent = 'Hide';
    } else {
        inp.type = 'password';
        if (btn) btn.textContent = 'Show';
    }
}

function passwordFieldHtml(id, labelText, placeholder = '', required = true, extraAttrs = '') {
    return `
        <div class="field">
            <label>${labelText}</label>
            <div class="pass-field-wrap">
                <input type="password" id="${id}" placeholder="${placeholder}" ${required ? 'required' : ''} ${extraAttrs}>
                <button type="button" class="pass-eye-btn" onclick="togglePasswordVisibility('${id}', this)">Show</button>
            </div>
        </div>
    `;
}

function toggleTheme() {
    state.theme = state.theme === 'dark' ? 'light' : 'dark';
    localStorage.setItem('dc_theme', state.theme);
    document.body.setAttribute('data-theme', state.theme);
    if (state.user || state.isAdmin) renderApp();
    else renderAuth();
}

function toggleLang() {
    state.lang = state.lang === 'en' ? 'bn' : 'en';
    localStorage.setItem('dc_lang', state.lang);
    if (state.user || state.isAdmin) renderApp();
    else renderAuth();
}

function toForm(obj) {
    return Object.entries(obj)
        .map(([k, v]) => `${encodeURIComponent(k)}=${encodeURIComponent(v ?? '')}`)
        .join('&');
}

async function postForm(url, data) {
    const res = await fetch(url, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: toForm(data)
    });
    return res.json();
}

async function postJson(url, data) {
    const res = await fetch(url, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(data)
    });
    return res.json();
}

function getVehiclePhotos(v) {
    if (Array.isArray(v.images) && v.images.length > 0) return v.images;
    const typeKey = Object.keys(DEFAULT_PHOTOS).find(
        k => k.toLowerCase() === (v.type || '').toLowerCase()
    );
    return DEFAULT_PHOTOS[typeKey] || DEFAULT_PHOTOS.Sedan;
}

function fallbackPhotoFor(type) {
    const key = Object.keys(DEFAULT_PHOTOS).find(k => k.toLowerCase() === (type || '').toLowerCase());
    return (DEFAULT_PHOTOS[key] || DEFAULT_PHOTOS.Sedan)[0];
}

function statusTag(status) {
    if (status === 'Available' || status === 'Returned') return `<span class="tag tag-ok">${status}</span>`;
    if (status === 'Under Maintenance') return `<span class="tag tag-warn">${status}</span>`;
    return `<span class="tag tag-bad">${status}</span>`;
}

function topUtilityButtons() {
    return `
        <button type="button" class="btn btn-ghost" style="padding:7px 11px; font-size:0.78rem;" onclick="toggleLang()">${state.lang === 'en' ? 'বাংলা' : 'EN'}</button>
        <button type="button" class="btn btn-ghost" style="padding:7px 11px; font-size:0.78rem;" onclick="toggleTheme()">${state.theme === 'dark' ? '☀️' : '🌙'}</button>
    `;
}

function estimatePhotosBytes(arr) {
    return arr.reduce((sum, item) => {
        if (typeof item !== 'string') return sum;
        if (item.startsWith('data:')) return sum + Math.round(item.length * 0.75);
        return sum + 64;
    }, 0);
}

function compressImageFile(file, maxW = 640, quality = 0.65) {
    return new Promise((resolve, reject) => {
        const reader = new FileReader();
        reader.onload = () => {
            const img = new Image();
            img.onload = () => {
                const scale = Math.min(1, maxW / img.width);
                const canvas = document.createElement('canvas');
                canvas.width = Math.max(1, Math.round(img.width * scale));
                canvas.height = Math.max(1, Math.round(img.height * scale));
                const ctx = canvas.getContext('2d');
                ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
                resolve(canvas.toDataURL('image/jpeg', quality));
            };
            img.onerror = reject;
            img.src = reader.result;
        };
        reader.onerror = reject;
        reader.readAsDataURL(file);
    });
}

async function handlePhotoFiles(inputEl, stripId) {
    const files = Array.from(inputEl.files || []);
    if (!files.length) return;
    for (const file of files) {
        if (!file.type.startsWith('image/')) continue;
        try {
            const dataUrl = await compressImageFile(file);
            if (estimatePhotosBytes([...state.draftPhotos, dataUrl]) > MAX_TOTAL_PHOTO_BYTES) {
                toast('Photo payload limit reached; use URLs for extra photos', 'error');
                break;
            }
            state.draftPhotos.push(dataUrl);
        } catch {
            toast('Could not process one image', 'error');
        }
    }
    inputEl.value = '';
    renderDraftPhotoStrip(stripId);
}

function addPhotoUrlsFromInput(inputId, stripId) {
    const el = document.getElementById(inputId);
    if (!el) return;
    const parts = el.value.split(/[\n,]+/).map(s => s.trim()).filter(Boolean);
    if (!parts.length) return;
    for (const url of parts) {
        state.draftPhotos.push(url);
    }
    el.value = '';
    renderDraftPhotoStrip(stripId);
}

function removeDraftPhoto(idx, stripId) {
    state.draftPhotos.splice(idx, 1);
    renderDraftPhotoStrip(stripId);
}

function setCoverPhoto(idx, stripId) {
    if (idx <= 0 || idx >= state.draftPhotos.length) return;
    const [picked] = state.draftPhotos.splice(idx, 1);
    state.draftPhotos.unshift(picked);
    renderDraftPhotoStrip(stripId);
    toast('Cover photo updated');
}

function renderDraftPhotoStrip(stripId) {
    const strip = document.getElementById(stripId);
    if (!strip) return;
    const kb = Math.round(estimatePhotosBytes(state.draftPhotos) / 1024);
    strip.innerHTML = state.draftPhotos.length
        ? state.draftPhotos.map((src, i) => `
            <div class="photo-thumb-wrap ${i === 0 ? 'is-cover' : ''}">
                <img src="${src}" alt="Preview ${i + 1}" onerror="this.src='${DEFAULT_PHOTOS.Sedan[0]}'">
                <button type="button" class="photo-del-btn" onclick="removeDraftPhoto(${i}, '${stripId}')" title="Remove">×</button>
                <button type="button" class="photo-cover-btn ${i === 0 ? 'active' : ''}" onclick="setCoverPhoto(${i}, '${stripId}')">${i === 0 ? 'Cover' : 'Set Cover'}</button>
            </div>
        `).join('') + `<span style="color:var(--muted); font-size:0.74rem; align-self:center;" class="mono">~${kb} KB</span>`
        : `<span style="color:var(--muted); font-size:0.78rem;">No custom photos added yet (default category photos will be used).</span>`;
}

function openConfirmModal(title, message, onConfirm) {
    state.confirmCallback = onConfirm;
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet" style="max-width:400px;">
            <h2 style="font-size:1.15rem; font-weight:800; margin-bottom:6px;">${title}</h2>
            <p style="color:var(--ink-2); font-size:0.88rem; margin-bottom:1.25rem;">${message}</p>
            <div style="display:flex; gap:10px;">
                <button type="button" class="btn btn-brand" style="background:var(--bad); color:#fff;" onclick="runConfirmedAction()">Confirm</button>
                <button type="button" class="btn btn-ghost" onclick="closeModal()">Cancel</button>
            </div>
        </div>
    `;
}

async function runConfirmedAction() {
    const fn = state.confirmCallback;
    closeModal();
    if (typeof fn === 'function') await fn();
}

// --- AUTH VIEW ---
function renderAuth() {
    const authEl = document.getElementById('authView');
    const appEl = document.getElementById('appView');
    appEl.classList.add('hidden');
    authEl.classList.remove('hidden');

    authEl.innerHTML = `
        <section class="auth-editorial">
            <div class="brand-mark">ChakaGo <span class="brand-badge">FLEET</span></div>
            <div>
                <h1>Reserve vehicles with zero friction.</h1>
                <p>Browse verified sedans, SUVs, and bikes with multi-photo views, self-drive or chauffeur booking, promo codes, instant receipts, and live fleet management.</p>
                <div class="spec-list">
                    <span class="spec-item">Multi-Photo Fleet</span>
                    <span class="spec-item">Self-Drive & With Driver</span>
                    <span class="spec-item">Promo Codes & Ratings</span>
                    <span class="spec-item">Instant Receipts & CSV</span>
                </div>
            </div>
            <div class="mono" style="font-size:0.78rem; color:var(--muted);">ChakaGo Mobility &bull; Ready to Ride</div>
        </section>
        <section class="auth-form-col">
            <div class="auth-box">
                <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:1rem; gap:8px;">
                    <div class="tabs-bar" style="margin-bottom:0;">
                        <button type="button" class="tab-btn ${state.authTab === 'login' ? 'active' : ''}" onclick="setAuthTab('login')">${t('signIn')}</button>
                        <button type="button" class="tab-btn ${state.authTab === 'register' ? 'active' : ''}" onclick="setAuthTab('register')">${t('register')}</button>
                    </div>
                    <div style="display:flex; gap:6px;">${topUtilityButtons()}</div>
                </div>
                ${state.authTab === 'login' ? renderLoginForm() : renderRegisterForm()}
            </div>
        </section>
    `;
}

function setAuthTab(tab) {
    state.authTab = tab;
    state.lockoutQuestion = '';
    renderAuth();
}

function renderLoginForm() {
    return `
        <h2 style="font-size:1.5rem; font-weight:800; margin-bottom:4px;">${t('welcomeBack')}</h2>
        <p style="color:var(--muted); font-size:0.88rem; margin-bottom:1.35rem;">${t('signInSub')}</p>
        <form onsubmit="submitLogin(event)">
            <div class="field">
                <label>${t('email')}</label>
                <input type="email" id="lEmail" required placeholder="you@example.com">
            </div>
            ${passwordFieldHtml('lPass', t('password'), 'Enter password', true)}
            <button class="btn btn-brand" type="submit">${t('continueBtn')}</button>
        </form>
        ${state.lockoutQuestion ? `
            <div class="lockout-box">
                <div style="font-weight:800; font-size:0.88rem; color:var(--bad); margin-bottom:4px;">Account Locked — Security Reset</div>
                <div class="mono" style="font-size:0.82rem; margin-bottom:10px; background:var(--surface); padding:8px; border-radius:8px;">${state.lockoutQuestion}</div>
                <form onsubmit="submitReset(event)">
                    <div class="field"><label>${t('secA')}</label><input type="text" id="rAns" required></div>
                    <div class="row-2">
                        ${passwordFieldHtml('rPass1', 'New Password', '', true)}
                        ${passwordFieldHtml('rPass2', 'Confirm', '', true)}
                    </div>
                    <button class="btn btn-brand" style="background:var(--bad); color:#fff;" type="submit">Unlock & Reset</button>
                </form>
            </div>
        ` : ''}
    `;
}

function renderRegisterForm() {
    return `
        <h2 style="font-size:1.5rem; font-weight:800; margin-bottom:4px;">${t('createAccount')}</h2>
        <p style="color:var(--muted); font-size:0.88rem; margin-bottom:1.35rem;">${t('regSub')}</p>
        <form onsubmit="submitRegister(event)">
            <div class="row-2">
                <div class="field"><label>${t('fullName')}</label><input type="text" id="rName" required></div>
                <div class="field"><label>${t('phone')}</label><input type="text" id="rPhone" required></div>
            </div>
            <div class="field"><label>${t('email')}</label><input type="email" id="rEmail" required></div>
            ${passwordFieldHtml('rPass', t('password'), '', true)}
            <div class="row-2">
                <div class="field">
                    <label>${t('secQ')}</label>
                    <select id="rSecQ" required>
                        ${SECURITY_QUESTION_SUGGESTIONS.map(q => `<option value="${q}">${q}</option>`).join('')}
                    </select>
                </div>
                <div class="field"><label>${t('secA')}</label><input type="text" id="rSecA" required></div>
            </div>
            <button class="btn btn-brand" type="submit">${t('createAccount')}</button>
        </form>
    `;
}

async function submitLogin(e) {
    e.preventDefault();
    const email = document.getElementById('lEmail').value.trim();
    const password = document.getElementById('lPass').value;

    const res = await postForm('/api/login', { email, password });
    if (isOk(res)) {
        if (res.role === 'admin') {
            state.isAdmin = true;
            state.user = null;
            state.adminTab = 'analytics';
            toast('Admin dashboard unlocked');
        } else {
            state.user = res.user;
            state.isAdmin = false;
            state.userTab = 'fleet';
            toast(`Signed in as ${state.user.name}`);
        }
        saveSession();
        renderApp();
    } else if (res.locked) {
        state.lockoutQuestion = res.sec_q || 'What is your favorite city?';
        toast(res.message || 'Account locked', 'error');
        renderAuth();
    } else {
        toast(res.message || 'Invalid credentials', 'error');
    }
}

async function submitRegister(e) {
    e.preventDefault();
    const res = await postForm('/api/register', {
        name: document.getElementById('rName').value.trim(),
        phone: document.getElementById('rPhone').value.trim(),
        email: document.getElementById('rEmail').value.trim(),
        password: document.getElementById('rPass').value,
        sec_q: document.getElementById('rSecQ').value.trim(),
        sec_a: document.getElementById('rSecA').value.trim()
    });
    toast(res.message || (isOk(res) ? 'Registered' : 'Registration failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        state.authTab = 'login';
        renderAuth();
    }
}

async function submitReset(e) {
    e.preventDefault();
    const p1 = document.getElementById('rPass1').value;
    const p2 = document.getElementById('rPass2').value;
    if (p1 !== p2) {
        toast('Passwords do not match', 'error');
        return;
    }
    const res = await postForm('/api/reset-password', {
        email: document.getElementById('lEmail').value.trim(),
        sec_a: document.getElementById('rAns').value.trim(),
        new_password: p1
    });
    toast(res.message || 'Password reset', isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        state.lockoutQuestion = '';
        renderAuth();
    }
}

function logout() {
    state.user = null;
    state.isAdmin = false;
    saveSession();
    toast('Signed out');
    renderAuth();
}

// --- APP SHELL ---
function renderApp() {
    document.getElementById('authView').classList.add('hidden');
    const appEl = document.getElementById('appView');
    appEl.classList.remove('hidden');

    const navItems = state.isAdmin
        ? [
            ['analytics', t('overview')],
            ['vehicles', t('vehicles')],
            ['bookings', t('allBookings')],
            ['users', t('customers')],
            ['add', t('addVehicle')],
            ['logs', t('auditLog')]
        ]
        : [
            ['fleet', t('fleet')],
            ['bookings', t('myRentals')],
            ['profile', t('profile')]
        ];

    const activeTab = state.isAdmin ? state.adminTab : state.userTab;

    appEl.innerHTML = `
        <header class="topbar">
            <div style="display:flex; align-items:center; gap:20px; flex-wrap:wrap;">
                <div class="brand-mark">ChakaGo <span class="brand-badge">${state.isAdmin ? 'ADMIN' : 'FLEET'}</span></div>
                <nav class="subnav">
                    ${navItems.map(([key, label]) => `
                        <button type="button" class="subnav-btn ${activeTab === key ? 'active' : ''}" onclick="switchSection('${key}')">${label}</button>
                    `).join('')}
                </nav>
            </div>
            <div class="topbar-right">
                <span class="chip-user">${state.isAdmin ? 'admin@rental.com' : state.user.name}</span>
                ${topUtilityButtons()}
                <button type="button" class="btn btn-soft-bad" onclick="logout()">${t('signOut')}</button>
            </div>
        </header>
        <div class="content" id="workspaceRoot"></div>
        <nav class="mobile-bottom-nav">
            ${navItems.map(([key, label]) => `
                <button type="button" class="${activeTab === key ? 'active' : ''}" onclick="switchSection('${key}')">${label}</button>
            `).join('')}
        </nav>
    `;

    if (state.isAdmin) loadAdminSection();
    else loadUserSection();
}

function switchSection(key) {
    if (key === 'add') state.draftPhotos = [];
    if (state.isAdmin) {
        state.adminTab = key;
        saveSession();
        loadAdminSection();
    } else {
        state.userTab = key;
        saveSession();
        loadUserSection();
    }
}

function renderSkeletonCards(count = 6) {
    return `<div class="cards-grid">${Array.from({ length: count }).map(() => `<div class="skel-card skeleton"></div>`).join('')}</div>`;
}

async function fetchVehiclesList() {
    const vRes = await fetch('/api/vehicles');
    const vData = await vRes.json();
    return Array.isArray(vData) ? vData : (vData.vehicles || []);
}

// --- USER WORKSPACE ---
async function loadUserSection() {
    const root = document.getElementById('workspaceRoot');
    if (state.userTab === 'fleet') {
        root.innerHTML = renderSkeletonCards(6);
    }

    state.vehicles = await fetchVehiclesList();
    const bRes = await fetch(`/api/rentals?email=${encodeURIComponent(state.user.email)}`);
    const bData = await bRes.json();
    state.userRentals = Array.isArray(bData) ? bData : (bData.rentals || []);

    const rentals = state.userRentals;
    const availCount = state.vehicles.filter(v => v.status === 'Available').length;
    const activeCount = rentals.filter(r => r.status === 'Active').length;

    const kpiHtml = `
        <div class="metrics-strip">
            <div class="metric-box"><span>${t('availVehicles')}</span><strong class="mono">${availCount}</strong></div>
            <div class="metric-box"><span>${t('activeBookings')}</span><strong class="mono" style="color:var(--brand);">${activeCount}</strong></div>
            <div class="metric-box"><span>${t('totalTrips')}</span><strong class="mono">${rentals.length}</strong></div>
        </div>
    `;

    if (state.userTab === 'fleet') {
        root.innerHTML = kpiHtml + renderFleetControls() + `<div class="cards-grid" id="fleetCards"></div>`;
        renderFleetCards();
    } else if (state.userTab === 'bookings') {
        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head"><h2>${t('myRentals')}</h2></div>
                <table>
                    <thead><tr><th>ID</th><th>Vehicle</th><th>Pickup & Mode</th><th>Period</th><th>Total</th><th>Gateway</th><th>Status</th><th>Action</th></tr></thead>
                    <tbody>
                        ${rentals.length ? rentals.map(r => `
                            <tr>
                                <td class="mono"><strong>${r.rental_id}</strong></td>
                                <td>${r.vehicle_name} <span class="mono" style="color:var(--muted);">(${r.vehicle_id})</span></td>
                                <td>${r.pickup_loc || 'Ashulia'} <span style="color:var(--muted);">&bull; ${r.driver_mode || 'Self-Drive'}</span></td>
                                <td class="mono">${r.start_date} &rarr; ${r.end_date}</td>
                                <td class="mono"><strong>${Number(r.total_cost).toFixed(0)} BDT</strong></td>
                                <td>${r.payment_method}</td>
                                <td>${statusTag(r.status)}</td>
                                <td style="display:flex; gap:6px; flex-wrap:wrap;">
                                    <button type="button" class="btn btn-ghost" style="padding:6px 10px; font-size:0.78rem;" onclick="openReceiptById('${r.rental_id}')">${t('receipt')}</button>
                                    ${r.status === 'Active' ? `
                                        <button type="button" class="btn btn-soft-warn" onclick="openExtendModal('${r.rental_id}','${r.vehicle_id}','${r.end_date}')">${t('extend')}</button>
                                        <button type="button" class="btn btn-soft-ok" onclick="openReturnModal('${r.rental_id}','${r.vehicle_id}')">${t('returnBtn')}</button>
                                        <button type="button" class="btn btn-soft-bad" onclick="confirmCancelRental('${r.rental_id}','${r.vehicle_id}')">${t('cancelBtn')}</button>
                                    ` : ''}
                                    ${r.status === 'Returned' ? `
                                        <button type="button" class="btn btn-soft-warn" onclick="openReviewModal('${r.rental_id}','${r.vehicle_id}','${r.vehicle_name}')">${t('rateBtn')}</button>
                                    ` : ''}
                                </td>
                            </tr>
                        `).join('') : '<tr><td colspan="8" style="color:var(--muted);">No rentals yet. Explore the Fleet tab to book your first ride.</td></tr>'}
                    </tbody>
                </table>
            </div>
        `;
    } else if (state.userTab === 'profile') {
        root.innerHTML = kpiHtml + `
            <div class="panel" style="max-width:620px;">
                <div class="panel-head"><h2>${t('profile')}</h2></div>
                <form onsubmit="submitProfile(event)">
                    <div class="row-2">
                        <div class="field"><label>${t('fullName')}</label><input type="text" id="pName" value="${state.user.name}" required></div>
                        <div class="field"><label>${t('phone')}</label><input type="text" id="pPhone" value="${state.user.phone}" required></div>
                    </div>
                    <div class="row-2">
                        <div class="field"><label>${t('email')}</label><input type="email" value="${state.user.email}" disabled></div>
                        ${passwordFieldHtml('pNewPass', 'New Password (optional)', 'Leave empty to keep', false)}
                    </div>
                    <button class="btn btn-brand" style="width:auto;" type="submit">Update Profile</button>
                </form>
            </div>
        `;
    }
}

function renderFleetControls() {
    const cats = ['All', 'Sedan', 'SUV', 'Bike'];
    return `
        <div class="controls-bar">
            <div class="cat-group">
                ${cats.map(c => `<button type="button" class="cat-pill ${state.category === c ? 'active' : ''}" onclick="setCat('${c}')">${c}</button>`).join('')}
            </div>
            <div class="search-sort">
                <input type="search" placeholder="Search model or ID..." value="${state.search}" oninput="setSearch(this.value)">
                <select onchange="setSort(this.value)">
                    <option value="default" ${state.sort === 'default' ? 'selected' : ''}>Sort: Default</option>
                    <option value="asc" ${state.sort === 'asc' ? 'selected' : ''}>Rate: Low &rarr; High</option>
                    <option value="desc" ${state.sort === 'desc' ? 'selected' : ''}>Rate: High &rarr; Low</option>
                </select>
            </div>
        </div>
    `;
}

function setCat(c) { state.category = c; loadUserSection(); }
function setSearch(q) { state.search = q.toLowerCase(); renderFleetCards(); }
function setSort(s) { state.sort = s; renderFleetCards(); }

function stepSlide(vehicleId, delta, total, e) {
    if (e) e.stopPropagation();
    const cur = state.cardSlide[vehicleId] || 0;
    state.cardSlide[vehicleId] = (cur + delta + total) % total;
    renderFleetCards();
}

function goSlide(vehicleId, idx, e) {
    if (e) e.stopPropagation();
    state.cardSlide[vehicleId] = idx;
    renderFleetCards();
}

async function openPhotoGallery(vehicleId) {
    const v = state.vehicles.find(item => item.id === vehicleId);
    if (!v) return;
    const photos = getVehiclePhotos(v);
    const activeIdx = Math.min(state.cardSlide[vehicleId] || 0, photos.length - 1);
    const fb = fallbackPhotoFor(v.type);
    let reviews = [];
    try {
        const rRes = await fetch(`/api/reviews?vehicle_id=${encodeURIComponent(vehicleId)}`);
        const rData = await rRes.json();
        reviews = Array.isArray(rData) ? rData : [];
    } catch {}

    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');

    overlay.innerHTML = `
        <div class="modal-sheet" style="max-width:620px;">
            <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:10px;">
                <div>
                    <h2 style="font-size:1.2rem; font-weight:800;">${v.name}</h2>
                    <span class="mono" style="font-size:0.78rem; color:var(--muted);">${v.id} &bull; ${v.type} &bull; ${v.seats || '4 Seats'} &bull; ${v.transmission || 'Auto'} &bull; ${v.fuel || 'Octane'}</span>
                </div>
                <button type="button" class="btn btn-ghost" style="padding:6px 12px;" onclick="closeModal()">&#10005;</button>
            </div>
            <div style="border-radius:12px; overflow:hidden; background:var(--surface-alt); margin-bottom:12px; max-height:360px;">
                <img id="galleryMainImg" src="${photos[activeIdx]}" alt="${v.name}" onerror="this.src='${fb}'" style="width:100%; height:340px; object-fit:cover; display:block;">
            </div>
            <div class="photo-preview-strip" style="margin-bottom:14px;">
                ${photos.map((src, i) => `
                    <div class="photo-thumb-wrap ${i === activeIdx ? 'is-cover' : ''}" style="width:88px; height:64px; cursor:pointer;" onclick="document.getElementById('galleryMainImg').src='${src}'">
                        <img src="${src}" alt="Photo ${i + 1}" onerror="this.src='${fb}'">
                    </div>
                `).join('')}
            </div>
            <div style="margin-bottom:14px;">
                <div style="font-size:0.84rem; font-weight:800; margin-bottom:8px;">Customer Reviews (${reviews.length})</div>
                ${reviews.length ? reviews.map(rv => `
                    <div class="review-item">
                        <div class="review-head">
                            <strong>${rv.user_email}</strong>
                            <span class="review-stars">${'&#9733;'.repeat(rv.rating)}${'&#9734;'.repeat(5 - rv.rating)} (${rv.rating}/5)</span>
                        </div>
                        <div style="color:var(--ink-2);">${rv.comment || 'Smooth trip.'}</div>
                    </div>
                `).join('') : `<div style="color:var(--muted); font-size:0.8rem;">No reviews yet for this vehicle.</div>`}
            </div>
            ${v.status === 'Available' ? `
                <div style="display:flex; gap:10px;">
                    <button type="button" class="btn btn-brand" onclick="closeModal(); openCheckout('${v.id}','${v.name}',${v.price});">${t('book')} ${v.name}</button>
                </div>
            ` : ''}
        </div>
    `;
}

function renderFleetCards() {
    const grid = document.getElementById('fleetCards');
    if (!grid) return;

    let list = state.vehicles.filter(v => v.status === 'Available');
    if (state.category !== 'All') {
        list = list.filter(v => v.type.toLowerCase() === state.category.toLowerCase());
    }
    if (state.search) {
        list = list.filter(v => v.name.toLowerCase().includes(state.search) || v.id.toLowerCase().includes(state.search));
    }
    if (state.sort === 'asc') list = [...list].sort((a, b) => a.price - b.price);
    if (state.sort === 'desc') list = [...list].sort((a, b) => b.price - a.price);

    grid.innerHTML = list.length ? list.map(v => {
        const photos = getVehiclePhotos(v);
        const fb = fallbackPhotoFor(v.type);
        const idx = (state.cardSlide[v.id] || 0) % photos.length;
        const revCount = Number(v.review_count || 0);
        const avgR = Number(v.avg_rating || 0).toFixed(1);
        return `
            <article class="v-card">
                <div>
                    <div class="v-head">
                        <span class="v-code mono">${v.id}</span>
                        <div style="display:flex; align-items:center; gap:6px;">
                            ${revCount > 0 ? `<span class="v-rating-pill mono">&#9733; ${avgR} (${revCount})</span>` : ''}
                            ${statusTag(v.status)}
                        </div>
                    </div>
                    <div class="v-photo-stage" onclick="openPhotoGallery('${v.id}')" title="Click to view gallery & reviews">
                        <img src="${photos[idx]}" alt="${v.name}" loading="lazy" onerror="this.src='${fb}'">
                        <span class="v-photo-count mono">${idx + 1}/${photos.length}</span>
                        ${photos.length > 1 ? `
                            <button type="button" class="v-arrow prev" onclick="stepSlide('${v.id}', -1, ${photos.length}, event)">&lsaquo;</button>
                            <button type="button" class="v-arrow next" onclick="stepSlide('${v.id}', 1, ${photos.length}, event)">&rsaquo;</button>
                            <div class="v-dots">
                                ${photos.map((_, d) => `<button type="button" class="v-dot ${d === idx ? 'active' : ''}" onclick="goSlide('${v.id}', ${d}, event)"></button>`).join('')}
                            </div>
                        ` : ''}
                    </div>
                    <div class="v-name">${v.name}</div>
                    <div class="v-meta">${v.type} &bull; Instant Pickup</div>
                    <div class="v-specs">
                        <span class="spec-chip">${v.seats || '4 Seats'}</span>
                        <span class="spec-chip">${v.transmission || 'Auto'}</span>
                        <span class="spec-chip">${v.fuel || 'Octane'}</span>
                    </div>
                </div>
                <div class="v-foot">
                    <div class="v-rate"><strong class="mono">${Number(v.price).toFixed(0)} BDT</strong> <small>/ day</small></div>
                    <button type="button" class="btn btn-brand" style="width:auto; padding:8px 14px; font-size:0.82rem;" onclick="openCheckout('${v.id}','${v.name}',${v.price})">${t('book')}</button>
                </div>
            </article>
        `;
    }).join('') : `<div class="panel"><p style="color:var(--muted);">No matching available vehicles.</p></div>`;
}

function hasDateConflict(vehicleId, startStr, endStr) {
    if (!startStr || !endStr) return null;
    const s = new Date(startStr);
    const e = new Date(endStr);
    if (isNaN(s) || isNaN(e) || e < s) return null;

    const conflicts = (state.allRentals.length ? state.allRentals : state.userRentals).filter(r =>
        r.vehicle_id === vehicleId &&
        r.status === 'Active' &&
        r.start_date <= endStr &&
        r.end_date >= startStr
    );
    return conflicts.length ? conflicts[0] : null;
}

function openCheckout(id, name, rate) {
    state.booking = {
        id, name, rate,
        days: 0, subtotal: 0, driverFee: 0, discount: 0, total: 0,
        driverMode: 'Self-Drive',
        pickupLoc: 'Ashulia',
        promoInput: '',
        appliedPromo: 'None',
        method: 'bKash',
        conflict: null
    };
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');

    overlay.innerHTML = `
        <div class="modal-sheet">
            <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:6px;">
                <h2 style="font-size:1.2rem; font-weight:800;">${name}</h2>
                <span class="v-code mono">${id}</span>
            </div>
            <p style="color:var(--muted); font-size:0.84rem; margin-bottom:1.15rem;">Rate: <strong class="mono">${Number(rate).toFixed(0)} BDT</strong> / day</p>
            <div id="conflictBanner" class="conflict-banner hidden"></div>
            <form onsubmit="submitBooking(event)">
                <div class="row-2">
                    <div class="field"><label>Start Date</label><input type="date" id="bStart" required onchange="syncBookingDatesAndCalc()"></div>
                    <div class="field"><label>End Date</label><input type="date" id="bEnd" required onchange="syncBookingDatesAndCalc()"></div>
                </div>
                <div class="row-2">
                    <div class="field">
                        <label>Driver Option</label>
                        <select id="bDriver" onchange="recalcFare()">
                            <option value="Self-Drive">Self-Drive (Free)</option>
                            <option value="With Driver">With Driver (+${DRIVER_DAILY_RATE} BDT/day)</option>
                        </select>
                    </div>
                    <div class="field">
                        <label>Pickup Location</label>
                        <select id="bPickup">
                            ${PICKUP_LOCATIONS.map(loc => `<option value="${loc}">${loc}</option>`).join('')}
                        </select>
                    </div>
                </div>
                <div class="field">
                    <label>Promo Code (Try: CHAKA10 or FIRST500)</label>
                    <div style="display:flex; gap:8px;">
                        <input type="text" id="bPromo" placeholder="Enter promo code" oninput="state.booking.promoInput = this.value">
                        <button type="button" class="btn btn-ghost" style="white-space:nowrap;" onclick="applyPromoCode()">Apply</button>
                    </div>
                    <div style="display:flex; gap:6px; margin-top:6px; flex-wrap:wrap;">
                        <button type="button" class="cat-pill" style="padding:4px 10px; font-size:0.73rem;" onclick="quickApplyPromo('CHAKA10')">Use CHAKA10 (-10%)</button>
                        <button type="button" class="cat-pill" style="padding:4px 10px; font-size:0.73rem;" onclick="quickApplyPromo('FIRST500')">Use FIRST500 (-500 BDT)</button>
                    </div>
                    <small id="promoMsg" style="display:block; margin-top:4px; color:var(--muted); font-size:0.76rem;"></small>
                </div>
                <div class="fare-slip">
                    <div class="fare-row"><span>Duration</span><span class="mono" id="fDays">0 days</span></div>
                    <div class="fare-row"><span>Vehicle Subtotal</span><span class="mono" id="fSub">0 BDT</span></div>
                    <div class="fare-row"><span>Driver Charge</span><span class="mono" id="fDriver">0 BDT</span></div>
                    <div class="fare-row"><span>Promo Discount</span><span class="mono" id="fDisc" style="color:var(--ok);">0 BDT</span></div>
                    <div class="fare-total"><span>Total Payable</span><span class="mono" id="fTotal">0 BDT</span></div>
                </div>
                <div class="field">
                    <label>Payment Method</label>
                    <div class="pay-grid">
                        ${['bKash', 'Nagad', 'Credit Card', 'Cash on Delivery'].map(m => `
                            <button type="button" class="pay-btn ${state.booking.method === m ? 'active' : ''}" onclick="pickMethod('${m}', this)">${m}</button>
                        `).join('')}
                    </div>
                </div>
                <div style="display:flex; gap:10px; margin-top:1.2rem;">
                    <button type="submit" id="bookSubmitBtn" class="btn btn-brand">Pay & Book</button>
                    <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
                </div>
            </form>
        </div>
    `;
}

function closeModal() {
    document.getElementById('modalOverlay').classList.add('hidden');
    state.booking = null;
    state.confirmCallback = null;
}

function pickMethod(m, btn) {
    state.booking.method = m;
    document.querySelectorAll('.pay-btn').forEach(b => b.classList.remove('active'));
    btn.classList.add('active');
}

function syncBookingDatesAndCalc() {
    const startEl = document.getElementById('bStart');
    const endEl = document.getElementById('bEnd');
    if (startEl && endEl && startEl.value) {
        endEl.min = startEl.value;
        if (endEl.value && endEl.value < startEl.value) {
            endEl.value = startEl.value;
        }
    }
    recalcFare();
}

function quickApplyPromo(code) {
    const inp = document.getElementById('bPromo');
    if (!inp) return;
    inp.value = code;
    if (state.booking) state.booking.promoInput = code;
    applyPromoCode();
}

function applyPromoCode() {
    if (!state.booking) return;
    const code = (document.getElementById('bPromo').value || '').trim().toUpperCase();
    const msgEl = document.getElementById('promoMsg');
    if (code === 'CHAKA10' || code === 'FIRST500') {
        state.booking.appliedPromo = code;
        msgEl.style.color = 'var(--ok)';
        msgEl.textContent = code === 'CHAKA10'
            ? 'CHAKA10 applied: 10% discount enabled.'
            : 'FIRST500 applied: 500 BDT flat discount enabled.';
    } else if (code === '') {
        state.booking.appliedPromo = 'None';
        msgEl.style.color = 'var(--muted)';
        msgEl.textContent = 'Promo cleared.';
    } else {
        state.booking.appliedPromo = 'None';
        msgEl.style.color = 'var(--bad)';
        msgEl.textContent = 'Invalid code. Try CHAKA10 or FIRST500.';
    }
    recalcFare();
}

function recalcFare() {
    if (!state.booking) return;
    const startStr = document.getElementById('bStart').value;
    const endStr = document.getElementById('bEnd').value;
    const s = new Date(startStr);
    const e = new Date(endStr);
    const driverMode = document.getElementById('bDriver').value;
    state.booking.driverMode = driverMode;

    const conflict = hasDateConflict(state.booking.id, startStr, endStr);
    state.booking.conflict = conflict;
    const banner = document.getElementById('conflictBanner');
    const submitBtn = document.getElementById('bookSubmitBtn');
    if (banner && submitBtn) {
        if (conflict) {
            banner.classList.remove('hidden');
            banner.textContent = `Date overlap detected: already booked ${conflict.start_date} to ${conflict.end_date}.`;
            submitBtn.disabled = true;
        } else {
            banner.classList.add('hidden');
            submitBtn.disabled = false;
        }
    }

    let days = 0, subtotal = 0, driverFee = 0, discount = 0, total = 0;
    if (!isNaN(s) && !isNaN(e) && e >= s) {
        days = Math.floor((e - s) / 86400000) + 1;
        subtotal = days * state.booking.rate;
        driverFee = driverMode === 'With Driver' ? days * DRIVER_DAILY_RATE : 0;
        const gross = subtotal + driverFee;

        if (state.booking.appliedPromo === 'CHAKA10') {
            discount = Math.round(gross * 0.10);
        } else if (state.booking.appliedPromo === 'FIRST500') {
            discount = Math.min(500, Math.max(0, gross - 100));
        }
        total = Math.max(0, gross - discount);
    }

    state.booking.days = days;
    state.booking.subtotal = subtotal;
    state.booking.driverFee = driverFee;
    state.booking.discount = discount;
    state.booking.total = total;

    document.getElementById('fDays').textContent = `${days} ${days === 1 ? 'day' : 'days'} (${Number(state.booking.rate).toLocaleString()}/d)`;
    document.getElementById('fSub').textContent = `${subtotal.toLocaleString()} BDT`;
    document.getElementById('fDriver').textContent = `${driverFee.toLocaleString()} BDT`;
    document.getElementById('fDisc').textContent = `-${discount.toLocaleString()} BDT`;
    document.getElementById('fTotal').textContent = `${total.toLocaleString()} BDT`;
}

async function submitBooking(e) {
    e.preventDefault();
    if (!state.booking || state.booking.conflict) {
        toast('Selected dates overlap an active booking', 'error');
        return;
    }
    if (state.booking.total <= 0) {
        toast('Choose valid start and end dates', 'error');
        return;
    }
    const pickupLoc = document.getElementById('bPickup').value;
    const driverMode = document.getElementById('bDriver').value;

    const payload = {
        user_email: state.user.email,
        vehicle_id: state.booking.id,
        vehicle_name: state.booking.name,
        start_date: document.getElementById('bStart').value,
        end_date: document.getElementById('bEnd').value,
        payment_method: state.booking.method,
        total_cost: state.booking.total,
        driver_mode: driverMode,
        pickup_loc: pickupLoc,
        promo_code: state.booking.appliedPromo
    };
    const res = await postForm('/api/book', payload);
    toast(res.message || (isOk(res) ? 'Booking confirmed!' : 'Booking failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        await loadUserSection();
        openReceiptModal({
            rental_id: res.rental_id || 'CONFIRMED',
            user_email: state.user.email,
            vehicle_id: payload.vehicle_id,
            vehicle_name: payload.vehicle_name,
            start_date: payload.start_date,
            end_date: payload.end_date,
            subtotal: state.booking.subtotal,
            driver_fee: state.booking.driverFee,
            discount: state.booking.discount,
            total_cost: res.total_cost ?? payload.total_cost,
            payment_method: payload.payment_method,
            driver_mode: payload.driver_mode,
            pickup_loc: payload.pickup_loc,
            promo_code: payload.promo_code,
            status: 'Active'
        });
    }
}

function openReceiptById(rentalId) {
    const rec = state.userRentals.find(r => r.rental_id === rentalId) || state.allRentals.find(r => r.rental_id === rentalId);
    if (rec) openReceiptModal(rec);
}

function openReceiptModal(r) {
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet">
            <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:10px;">
                <h2 style="font-size:1.2rem; font-weight:800;">Booking Receipt</h2>
                ${statusTag(r.status)}
            </div>
            <div class="fare-slip">
                <div class="fare-row"><span>Rental ID</span><span class="mono"><strong>${r.rental_id}</strong></span></div>
                <div class="fare-row"><span>Customer</span><span>${r.user_email || (state.user ? state.user.email : '')}</span></div>
                <div class="fare-row"><span>Vehicle</span><span>${r.vehicle_name} (${r.vehicle_id})</span></div>
                <div class="fare-row"><span>Pickup & Mode</span><span>${r.pickup_loc || 'Ashulia'} &bull; ${r.driver_mode || 'Self-Drive'}</span></div>
                <div class="fare-row"><span>Promo Code</span><span class="mono">${r.promo_code && r.promo_code !== 'None' ? r.promo_code : 'None'}</span></div>
                <div class="fare-row"><span>Dates</span><span class="mono">${r.start_date} &rarr; ${r.end_date}</span></div>
                <div class="fare-row"><span>Gateway</span><span>${r.payment_method}</span></div>
                <div class="fare-total"><span>Total Paid</span><span class="mono">${Number(r.total_cost).toLocaleString()} BDT</span></div>
            </div>
            <div class="no-print" style="display:flex; gap:10px;">
                <button type="button" class="btn btn-brand" onclick="window.print()">Print Receipt</button>
                <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
            </div>
        </div>
    `;
}

function openReviewModal(rentalId, vehicleId, vehicleName) {
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet">
            <h2 style="font-size:1.15rem; font-weight:800; margin-bottom:6px;">Rate Your Trip &mdash; ${vehicleName}</h2>
            <p style="color:var(--muted); font-size:0.84rem; margin-bottom:1rem;">Booking ID: <span class="mono">${rentalId}</span></p>
            <form onsubmit="submitReview(event, '${rentalId}', '${vehicleId}')">
                <div class="field">
                    <label>Rating (1 to 5 Stars)</label>
                    <select id="revRating" required>
                        <option value="5">&#9733;&#9733;&#9733;&#9733;&#9733; &mdash; 5 / 5 (Excellent)</option>
                        <option value="4">&#9733;&#9733;&#9733;&#9733;&#9734; &mdash; 4 / 5 (Very Good)</option>
                        <option value="3">&#9733;&#9733;&#9733;&#9734;&#9734; &mdash; 3 / 5 (Good)</option>
                        <option value="2">&#9733;&#9733;&#9734;&#9734;&#9734; &mdash; 2 / 5 (Fair)</option>
                        <option value="1">&#9733;&#9734;&#9734;&#9734;&#9734; &mdash; 1 / 5 (Poor)</option>
                    </select>
                </div>
                <div class="field">
                    <label>Short Review</label>
                    <textarea id="revComment" rows="3" placeholder="How was the vehicle condition, pickup, and overall experience?" required></textarea>
                </div>
                <div style="display:flex; gap:10px;">
                    <button type="submit" class="btn btn-brand">Submit Review</button>
                    <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
                </div>
            </form>
        </div>
    `;
}

async function submitReview(e, rentalId, vehicleId) {
    e.preventDefault();
    const res = await postForm('/api/reviews', {
        rental_id: rentalId,
        vehicle_id: vehicleId,
        user_email: state.user.email,
        rating: Number(document.getElementById('revRating').value),
        comment: document.getElementById('revComment').value.trim()
    });
    toast(res.message || (isOk(res) ? 'Review submitted' : 'Failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        closeModal();
        loadUserSection();
    }
}

function openExtendModal(rentalId, vehicleId, currentEnd) {
    const v = state.vehicles.find(item => item.id === vehicleId);
    const rate = v ? Number(v.price) : 2000;
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet">
            <h2 style="font-size:1.15rem; font-weight:800; margin-bottom:6px;">Extend Trip &mdash; ${rentalId}</h2>
            <p style="color:var(--muted); font-size:0.84rem; margin-bottom:1rem;">Current End Date: <span class="mono">${currentEnd}</span> &bull; Rate: <span class="mono">${rate} BDT/day</span></p>
            <form onsubmit="submitExtend(event, '${rentalId}', '${currentEnd}', ${rate})">
                <div class="field"><label>New End Date</label><input type="date" id="extEnd" min="${currentEnd}" required onchange="calcExtra('${currentEnd}', ${rate})"></div>
                <div class="fare-slip">
                    <div class="fare-row"><span>Extra Days</span><span class="mono" id="extDays">0</span></div>
                    <div class="fare-total"><span>Additional Charge</span><span class="mono" id="extCost">0 BDT</span></div>
                </div>
                <div style="display:flex; gap:10px;">
                    <button type="submit" class="btn btn-brand">Confirm Extension</button>
                    <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
                </div>
            </form>
        </div>
    `;
}

function calcExtra(currentEnd, rate) {
    const oldD = new Date(currentEnd);
    const newD = new Date(document.getElementById('extEnd').value);
    let days = 0;
    if (!isNaN(oldD) && !isNaN(newD) && newD > oldD) {
        days = Math.floor((newD - oldD) / 86400000);
    }
    document.getElementById('extDays').textContent = `${days}`;
    document.getElementById('extCost').textContent = `${(days * rate).toLocaleString()} BDT`;
    return { days, cost: days * rate };
}

async function submitExtend(e, rentalId, currentEnd, rate) {
    e.preventDefault();
    const newEnd = document.getElementById('extEnd').value;
    const { days } = calcExtra(currentEnd, rate);
    if (days <= 0) {
        toast('Select a date after current end date', 'error');
        return;
    }
    const res = await postForm('/api/rentals/extend', {
        rental_id: rentalId,
        new_end_date: newEnd
    });
    toast(res.message || (isOk(res) ? 'Trip extended' : 'Extension failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        closeModal();
        loadUserSection();
    }
}

function openReturnModal(rentalId, vehicleId) {
    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet">
            <h2 style="font-size:1.15rem; font-weight:800; margin-bottom:6px;">Return Vehicle &mdash; ${rentalId}</h2>
            <p style="color:var(--muted); font-size:0.84rem; margin-bottom:1rem;">Add an optional condition or fuel note before returning.</p>
            <form onsubmit="submitReturn(event, '${rentalId}', '${vehicleId}')">
                <div class="field"><label>Return / Fuel Note (optional)</label><input type="text" id="retNote" placeholder="Full tank, clean interior"></div>
                <div style="display:flex; gap:10px;">
                    <button type="submit" class="btn btn-brand">Complete Return</button>
                    <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
                </div>
            </form>
        </div>
    `;
}

async function submitReturn(e, rentalId, vehicleId) {
    e.preventDefault();
    const note = document.getElementById('retNote').value.trim();
    const res = await postForm('/api/rentals/return', { rental_id: rentalId, vehicle_id: vehicleId, note });
    toast(res.message || (isOk(res) ? 'Vehicle returned' : 'Return failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        closeModal();
        loadUserSection();
    }
}

function confirmCancelRental(rental_id, vehicle_id) {
    openConfirmModal(
        'Cancel Rental',
        `Cancel booking ${rental_id} and release vehicle ${vehicle_id}?`,
        () => cancelRental(rental_id, vehicle_id)
    );
}

async function cancelRental(rental_id, vehicle_id) {
    const res = await postForm('/api/rentals/cancel', { rental_id, vehicle_id });
    toast(res.message || (isOk(res) ? 'Rental cancelled' : 'Cancel failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) loadUserSection();
}

async function submitProfile(e) {
    e.preventDefault();
    const res = await postForm('/api/profile', {
        email: state.user.email,
        name: document.getElementById('pName').value.trim(),
        phone: document.getElementById('pPhone').value.trim(),
        new_password: document.getElementById('pNewPass').value
    });
    toast(res.message || (isOk(res) ? 'Profile updated' : 'Update failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        state.user.name = document.getElementById('pName').value.trim();
        state.user.phone = document.getElementById('pPhone').value.trim();
        saveSession();
        renderApp();
    }
}

// --- ADMIN WORKSPACE ---
async function loadAdminSection() {
    const root = document.getElementById('workspaceRoot');
    const aRes = await fetch('/api/analytics');
    const aData = await aRes.json();
    const gw = aData.gateways || {};

    const kpiHtml = `
        <div class="metrics-strip">
            <div class="metric-box"><span>${t('totalRevenue')}</span><strong class="mono" style="color:var(--ok);">${Number(aData.total_revenue || 0).toLocaleString()} BDT</strong></div>
            <div class="metric-box"><span>${t('activeRentals')}</span><strong class="mono">${aData.active_rentals || 0}</strong></div>
            <div class="metric-box"><span>${t('totalFleet')}</span><strong class="mono" style="color:var(--brand);">${aData.total_fleet || 0}</strong></div>
        </div>
    `;

    if (state.adminTab === 'analytics') {
        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head">
                    <h2>Operations, Gateway Revenue & Reporting</h2>
                    <a href="/api/export-csv" class="btn btn-ghost" style="text-decoration:none; font-size:0.82rem;" download="rentals_report.csv">Download CSV</a>
                </div>
                <div class="gateway-grid">
                    <div class="gateway-card"><span>bKash</span><strong class="mono">${Number(gw.bKash || 0).toLocaleString()} BDT</strong></div>
                    <div class="gateway-card"><span>Nagad</span><strong class="mono">${Number(gw.Nagad || 0).toLocaleString()} BDT</strong></div>
                    <div class="gateway-card"><span>Credit Card</span><strong class="mono">${Number(gw['Credit Card'] || 0).toLocaleString()} BDT</strong></div>
                    <div class="gateway-card"><span>Cash on Delivery</span><strong class="mono">${Number(gw['Cash on Delivery'] || 0).toLocaleString()} BDT</strong></div>
                    <div class="gateway-card"><span>With Driver Trips</span><strong class="mono">${Number(aData.driver_trips || 0)}</strong></div>
                    <div class="gateway-card"><span>Promo Trips</span><strong class="mono">${Number(aData.promo_trips || 0)}</strong></div>
                </div>
            </div>
        `;
    } else if (state.adminTab === 'vehicles') {
        state.vehicles = await fetchVehiclesList();
        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head"><h2>${t('vehicles')}</h2></div>
                <table>
                    <thead><tr><th>ID</th><th>Photo</th><th>Vehicle</th><th>Specs</th><th>Rate/Day</th><th>Status</th><th>Quick Action</th></tr></thead>
                    <tbody>
                        ${state.vehicles.length ? state.vehicles.map(v => {
                            const photos = getVehiclePhotos(v);
                            const fb = fallbackPhotoFor(v.type);
                            return `
                                <tr>
                                    <td class="mono"><strong>${v.id}</strong></td>
                                    <td>
                                        <img src="${photos[0]}" alt="${v.name}" onerror="this.src='${fb}'" style="width:54px; height:38px; object-fit:cover; border-radius:6px; cursor:pointer;" onclick="openPhotoGallery('${v.id}')">
                                        <span class="mono" style="font-size:0.72rem; color:var(--muted);">(${photos.length})</span>
                                    </td>
                                    <td>${v.name} <span style="color:var(--muted);">&bull; ${v.type}</span></td>
                                    <td><span class="spec-chip">${v.seats || '4 Seats'}</span> <span class="spec-chip">${v.transmission || 'Auto'}</span> <span class="spec-chip">${v.fuel || 'Octane'}</span></td>
                                    <td class="mono">${Number(v.price).toFixed(0)} BDT</td>
                                    <td>${statusTag(v.status)}</td>
                                    <td style="display:flex; gap:6px; align-items:center; flex-wrap:wrap;">
                                        <select onchange="quickStatus('${v.id}', this.value)" style="width:auto; padding:5px 8px; font-size:0.78rem;">
                                            <option value="Available" ${v.status === 'Available' ? 'selected' : ''}>Available</option>
                                            <option value="Rented" ${v.status === 'Rented' ? 'selected' : ''}>Rented</option>
                                            <option value="Under Maintenance" ${v.status === 'Under Maintenance' ? 'selected' : ''}>Under Maintenance</option>
                                        </select>
                                        <button type="button" class="btn btn-ghost" style="padding:6px 10px; font-size:0.78rem;" onclick="openEditVehicleModal('${v.id}')">${t('editBtn')}</button>
                                        <button type="button" class="btn btn-soft-bad" onclick="confirmRemoveVehicle('${v.id}','${v.name}')">${t('deleteBtn')}</button>
                                    </td>
                                </tr>
                            `;
                        }).join('') : '<tr><td colspan="7" style="color:var(--muted);">No vehicles in fleet yet.</td></tr>'}
                    </tbody>
                </table>
            </div>
        `;
    } else if (state.adminTab === 'bookings') {
        const rRes = await fetch('/api/rentals');
        const rData = await rRes.json();
        state.allRentals = Array.isArray(rData) ? rData : (rData.rentals || []);

        const filtered = state.allRentals.filter(r => {
            const matchesStatus = state.adminBookingStatus === 'All' || r.status === state.adminBookingStatus;
            const q = state.adminBookingQuery.toLowerCase();
            const matchesQuery = !q ||
                String(r.rental_id || '').toLowerCase().includes(q) ||
                String(r.user_email || '').toLowerCase().includes(q) ||
                String(r.vehicle_name || '').toLowerCase().includes(q);
            return matchesStatus && matchesQuery;
        });

        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head">
                    <h2>${t('allBookings')}</h2>
                    <div class="filter-inline">
                        <input type="search" placeholder="Search ID, email, vehicle..." value="${state.adminBookingQuery}" oninput="state.adminBookingQuery = this.value; loadAdminSection();">
                        <select onchange="state.adminBookingStatus = this.value; loadAdminSection();">
                            ${['All', 'Active', 'Returned', 'Cancelled'].map(st => `<option value="${st}" ${state.adminBookingStatus === st ? 'selected' : ''}>${st}</option>`).join('')}
                        </select>
                    </div>
                </div>
                <table>
                    <thead><tr><th>ID</th><th>Customer</th><th>Vehicle</th><th>Pickup & Mode</th><th>Period</th><th>Total</th><th>Gateway</th><th>Status</th><th>Action</th></tr></thead>
                    <tbody>
                        ${filtered.length ? filtered.map(r => `
                            <tr>
                                <td class="mono"><strong>${r.rental_id}</strong></td>
                                <td>${r.user_email}</td>
                                <td>${r.vehicle_name} <span class="mono" style="color:var(--muted);">(${r.vehicle_id})</span></td>
                                <td>${r.pickup_loc || 'Ashulia'} <span style="color:var(--muted);">&bull; ${r.driver_mode || 'Self-Drive'}</span></td>
                                <td class="mono">${r.start_date} &rarr; ${r.end_date}</td>
                                <td class="mono"><strong>${Number(r.total_cost).toFixed(0)} BDT</strong></td>
                                <td>${r.payment_method}</td>
                                <td>${statusTag(r.status)}</td>
                                <td style="display:flex; gap:6px; flex-wrap:wrap;">
                                    <button type="button" class="btn btn-ghost" style="padding:6px 10px; font-size:0.78rem;" onclick="openReceiptById('${r.rental_id}')">${t('receipt')}</button>
                                    ${r.status === 'Active' ? `
                                        <button type="button" class="btn btn-soft-ok" onclick="adminForceAction('/api/rentals/return', '${r.rental_id}', '${r.vehicle_id}')">${t('returnBtn')}</button>
                                        <button type="button" class="btn btn-soft-bad" onclick="adminForceAction('/api/rentals/cancel', '${r.rental_id}', '${r.vehicle_id}')">${t('cancelBtn')}</button>
                                    ` : ''}
                                </td>
                            </tr>
                        `).join('') : '<tr><td colspan="9" style="color:var(--muted);">No matching bookings found.</td></tr>'}
                    </tbody>
                </table>
            </div>
        `;
    } else if (state.adminTab === 'users') {
        const uRes = await fetch('/api/users');
        const uData = await uRes.json();
        const users = Array.isArray(uData) ? uData : (uData.users || []);
        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head"><h2>${t('customers')}</h2></div>
                <table>
                    <thead><tr><th>Name</th><th>Email</th><th>Phone</th></tr></thead>
                    <tbody>
                        ${users.length ? users.map(u => `
                            <tr><td><strong>${u.name}</strong></td><td>${u.email}</td><td class="mono">${u.phone}</td></tr>
                        `).join('') : '<tr><td colspan="3" style="color:var(--muted);">No customers registered.</td></tr>'}
                    </tbody>
                </table>
            </div>
        `;
    } else if (state.adminTab === 'add') {
        root.innerHTML = kpiHtml + `
            <div class="panel" style="max-width:600px;">
                <div class="panel-head"><h2>${t('addVehicle')}</h2></div>
                <form onsubmit="submitAddVehicle(event)">
                    <div class="row-2">
                        <div class="field"><label>ID</label><input type="text" id="vId" required placeholder="V105"></div>
                        <div class="field"><label>Category</label><input type="text" id="vType" required placeholder="Sedan"></div>
                    </div>
                    <div class="field"><label>Model Name</label><input type="text" id="vName" required placeholder="Honda Accord"></div>
                    <div class="row-2">
                        <div class="field"><label>Rate / Day (BDT)</label><input type="number" step="0.01" id="vPrice" required placeholder="4500"></div>
                        <div class="field">
                            <label>Status</label>
                            <select id="vStatus">
                                <option value="Available">Available</option>
                                <option value="Under Maintenance">Under Maintenance</option>
                                <option value="Rented">Rented</option>
                            </select>
                        </div>
                    </div>
                    <div class="row-3">
                        <div class="field"><label>Seats</label><input type="text" id="vSeats" value="4 Seats" placeholder="4 Seats"></div>
                        <div class="field">
                            <label>Transmission</label>
                            <select id="vTrans">
                                <option value="Auto">Auto</option>
                                <option value="Manual">Manual</option>
                            </select>
                        </div>
                        <div class="field">
                            <label>Fuel</label>
                            <select id="vFuel">
                                <option value="Octane">Octane</option>
                                <option value="Hybrid">Hybrid</option>
                                <option value="Diesel">Diesel</option>
                            </select>
                        </div>
                    </div>
                    <div class="field">
                        <label>Upload Multiple Photos (from PC)</label>
                        <input type="file" accept="image/*" multiple onchange="handlePhotoFiles(this, 'addPhotoStrip')">
                    </div>
                    <div class="field">
                        <label>Or Add Image URLs (comma or newline separated)</label>
                        <div style="display:flex; gap:8px;">
                            <input type="text" id="addPhotoUrl" placeholder="https://.../front.jpg, https://.../interior.jpg">
                            <button type="button" class="btn btn-ghost" style="white-space:nowrap;" onclick="addPhotoUrlsFromInput('addPhotoUrl', 'addPhotoStrip')">+ Add URL</button>
                        </div>
                        <div class="photo-preview-strip" id="addPhotoStrip"></div>
                    </div>
                    <button type="submit" class="btn btn-brand" style="width:auto;">Save Vehicle</button>
                </form>
            </div>
        `;
        renderDraftPhotoStrip('addPhotoStrip');
    } else if (state.adminTab === 'logs') {
        const lRes = await fetch('/api/logs');
        const lData = await lRes.json();
        const logs = Array.isArray(lData) ? lData : (lData.logs || []);
        const q = state.adminLogQuery.toLowerCase();
        const filteredLogs = logs.filter(item => {
            const text = typeof item === 'string' ? item : `[${item.timestamp}] ${item.action}: ${item.details}`;
            return !q || text.toLowerCase().includes(q);
        });
        root.innerHTML = kpiHtml + `
            <div class="panel">
                <div class="panel-head">
                    <h2>${t('auditLog')}</h2>
                    <div class="filter-inline">
                        <input type="search" placeholder="Filter logs..." value="${state.adminLogQuery}" oninput="state.adminLogQuery = this.value; loadAdminSection();">
                    </div>
                </div>
                <div class="log-box mono">
                    ${filteredLogs.length ? filteredLogs.map(item => `<div>${typeof item === 'string' ? item : `[${item.timestamp}] ${item.action}: ${item.details}`}</div>`).join('') : '<div>No matching log entries.</div>'}
                </div>
            </div>
        `;
    }
}

function openEditVehicleModal(id) {
    const v = state.vehicles.find(item => item.id === id);
    if (!v) return;
    state.draftPhotos = Array.isArray(v.images) && v.images.length ? [...v.images] : [...getVehiclePhotos(v)];

    const overlay = document.getElementById('modalOverlay');
    overlay.classList.remove('hidden');
    overlay.innerHTML = `
        <div class="modal-sheet">
            <h2 style="font-size:1.15rem; font-weight:800; margin-bottom:1rem;">Edit Vehicle &mdash; ${v.id}</h2>
            <form onsubmit="submitEditVehicle(event, '${v.id}')">
                <div class="field"><label>Model Name</label><input type="text" id="eName" value="${v.name}" required></div>
                <div class="row-2">
                    <div class="field"><label>Category</label><input type="text" id="eType" value="${v.type}" required></div>
                    <div class="field"><label>Rate / Day (BDT)</label><input type="number" step="0.01" id="ePrice" value="${v.price}" required></div>
                </div>
                <div class="field">
                    <label>Status</label>
                    <select id="eStatus">
                        <option value="Available" ${v.status === 'Available' ? 'selected' : ''}>Available</option>
                        <option value="Rented" ${v.status === 'Rented' ? 'selected' : ''}>Rented</option>
                        <option value="Under Maintenance" ${v.status === 'Under Maintenance' ? 'selected' : ''}>Under Maintenance</option>
                    </select>
                </div>
                <div class="row-3">
                    <div class="field"><label>Seats</label><input type="text" id="eSeats" value="${v.seats || '4 Seats'}"></div>
                    <div class="field">
                        <label>Transmission</label>
                        <select id="eTrans">
                            <option value="Auto" ${(v.transmission || 'Auto') === 'Auto' ? 'selected' : ''}>Auto</option>
                            <option value="Manual" ${v.transmission === 'Manual' ? 'selected' : ''}>Manual</option>
                        </select>
                    </div>
                    <div class="field">
                        <label>Fuel</label>
                        <select id="eFuel">
                            <option value="Octane" ${(v.fuel || 'Octane') === 'Octane' ? 'selected' : ''}>Octane</option>
                            <option value="Hybrid" ${v.fuel === 'Hybrid' ? 'selected' : ''}>Hybrid</option>
                            <option value="Diesel" ${v.fuel === 'Diesel' ? 'selected' : ''}>Diesel</option>
                        </select>
                    </div>
                </div>
                <div class="field">
                    <label>Upload More Photos (from PC)</label>
                    <input type="file" accept="image/*" multiple onchange="handlePhotoFiles(this, 'editPhotoStrip')">
                </div>
                <div class="field">
                    <label>Add Image URL(s)</label>
                    <div style="display:flex; gap:8px;">
                        <input type="text" id="editPhotoUrl" placeholder="https://.../side.jpg">
                        <button type="button" class="btn btn-ghost" style="white-space:nowrap;" onclick="addPhotoUrlsFromInput('editPhotoUrl', 'editPhotoStrip')">+ Add</button>
                    </div>
                    <div class="photo-preview-strip" id="editPhotoStrip"></div>
                </div>
                <div style="display:flex; gap:10px;">
                    <button type="submit" class="btn btn-brand">Save Changes</button>
                    <button type="button" class="btn btn-ghost" onclick="closeModal()">Close</button>
                </div>
            </form>
        </div>
    `;
    renderDraftPhotoStrip('editPhotoStrip');
}

async function submitEditVehicle(e, id) {
    e.preventDefault();
    const res = await postJson('/api/vehicles/update', {
        id,
        name: document.getElementById('eName').value.trim(),
        type: document.getElementById('eType').value.trim(),
        price: Number(document.getElementById('ePrice').value),
        status: document.getElementById('eStatus').value,
        seats: document.getElementById('eSeats').value.trim(),
        transmission: document.getElementById('eTrans').value,
        fuel: document.getElementById('eFuel').value,
        images: state.draftPhotos
    });
    toast(res.message || (isOk(res) ? 'Vehicle updated' : 'Update failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        state.draftPhotos = [];
        closeModal();
        loadAdminSection();
    }
}

async function adminForceAction(url, rental_id, vehicle_id) {
    const res = await postForm(url, { rental_id, vehicle_id, note: 'Admin action' });
    toast(res.message || (isOk(res) ? 'Action completed' : 'Action failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) loadAdminSection();
}

async function quickStatus(id, status) {
    const res = await postForm('/api/vehicles/status', { id, status });
    toast(res.message || (isOk(res) ? 'Status updated' : 'Update failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) loadAdminSection();
}

function confirmRemoveVehicle(id, name) {
    openConfirmModal(
        'Delete Vehicle',
        `Remove ${name} (${id}) from the fleet permanently?`,
        () => removeVehicle(id)
    );
}

async function removeVehicle(id) {
    const res = await postForm('/api/vehicles/delete', { id });
    toast(res.message || (isOk(res) ? 'Vehicle deleted' : 'Delete failed'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) loadAdminSection();
}

async function submitAddVehicle(e) {
    e.preventDefault();
    const res = await postJson('/api/vehicles', {
        id: document.getElementById('vId').value.trim(),
        type: document.getElementById('vType').value.trim(),
        name: document.getElementById('vName').value.trim(),
        price: Number(document.getElementById('vPrice').value),
        status: document.getElementById('vStatus').value,
        seats: document.getElementById('vSeats').value.trim(),
        transmission: document.getElementById('vTrans').value,
        fuel: document.getElementById('vFuel').value,
        images: state.draftPhotos
    });
    toast(res.message || (isOk(res) ? 'Vehicle added' : 'Failed to add vehicle'), isOk(res) ? 'ok' : 'error');
    if (isOk(res)) {
        state.draftPhotos = [];
        state.adminTab = 'vehicles';
        saveSession();
        loadAdminSection();
    }
}

if (restoreSession()) renderApp();
else renderAuth();
