// Optional local configuration loaded from config.js
const firebaseConfig = window.MEMORY_BOX_CONFIG || null;

function isValidFirebaseConfig(cfg) {
    if (!cfg || !cfg.apiKey || !cfg.databaseURL) return false;
    const placeholders = ['YOUR_API_KEY', 'YOUR_PROJECT_ID'];
    return !placeholders.some(p =>
        String(cfg.apiKey).includes(p) || String(cfg.databaseURL).includes(p)
    );
}

const isDemoMode = !isValidFirebaseConfig(firebaseConfig) || typeof firebase === 'undefined';

let database = null;
let deviceRef = null;

if (!isDemoMode) {
    // Compat SDK syntax is used so the app can run directly over file:// as well as HTTP
    firebase.initializeApp(firebaseConfig);
    database = firebase.database();
    deviceRef = database.ref('device');
}

// DOM Elements
const connectionStatus = document.getElementById('connection-status');
const prismContainer = document.getElementById('prism');
const prevBtn = document.getElementById('prev-btn');
const nextBtn = document.getElementById('next-btn');
const indexDisplay = document.getElementById('index-display');
const speedSlider = document.getElementById('speed-slider');
const speedValue = document.getElementById('speed-value');
const ledToggle = document.getElementById('led-toggle');
const powerBtn = document.getElementById('power-btn');
const settingsBtn = document.getElementById('settings-btn');
const slideToggle = document.getElementById('slide-toggle');
const slideTime = document.getElementById('slide-time');
const settingsModal = document.getElementById('settings-modal');
const settingsCloseBtn = document.getElementById('settings-close-btn');
const calConfirmBtn = document.getElementById('cal-confirm-btn');
const splashScreen = document.getElementById('splash-screen');

// State
let currentPhotoIndex = 1;
const TOTAL_FACES = 8;
let isUpdatingFromFirebase = false;

// Splash Screen State
let hasInitialData = false;
let isConnected = false;
let splashHidden = false;

function hideSplash(delay = 800) {
    if (splashHidden) return;
    splashHidden = true;
    setTimeout(() => {
        splashScreen.classList.add('hidden');
    }, delay);
}

function checkAndHideSplash() {
    if (!splashHidden && isConnected && hasInitialData) {
        hideSplash(800);
    }
}

// Fallback: ensure splash screen always dismisses on slow/offline networks
setTimeout(() => hideSplash(0), 5000);

// Initialize 3D Prism Faces
function initPrism() {
    for (let i = 1; i <= TOTAL_FACES; i++) {
        const item = document.createElement('div');
        item.classList.add('prism-item');

        if (i === TOTAL_FACES) {
            // Face 8 represents the dark standby state when the prism is parked
            item.classList.add('black-screen');
        } else {
            const img = document.createElement('img');
            img.src = `./assets/samples/${i}.webp`;
            img.alt = `Sample Face ${i}`;
            img.decoding = 'async'; // Prevent main-thread stalls while decoding large images
            img.fetchPriority = 'high';
            img.onerror = () => {
                // Render a clean placeholder card when sample images are omitted
                const placeholder = document.createElement('div');
                placeholder.className = 'placeholder-face';
                placeholder.innerHTML = `<span>0${i}</span><div>Face ${i}</div>`;
                img.replaceWith(placeholder);
            };
            item.appendChild(img);
        }

        prismContainer.appendChild(item);
    }
    updatePrismView();
}

function updatePrismView() {
    const items = prismContainer.children;

    for (let i = 0; i < items.length; i++) {
        const item = items[i];
        const index = i + 1;

        item.classList.remove('active', 'prev', 'next', 'hidden');

        if (index === currentPhotoIndex) {
            item.classList.add('active');
        } else if (index === currentPhotoIndex - 1 || (currentPhotoIndex === 1 && index === TOTAL_FACES)) {
            item.classList.add('prev');
        } else if (index === currentPhotoIndex + 1 || (currentPhotoIndex === TOTAL_FACES && index === 1)) {
            item.classList.add('next');
        } else {
            item.classList.add('hidden');
        }
    }

    indexDisplay.textContent = `${currentPhotoIndex} / ${TOTAL_FACES}`;
    updatePowerBtnState();
}

function updatePowerBtnState() {
    // Device is considered off only when parked on face 8 with LEDs disabled
    const isOff = (currentPhotoIndex === TOTAL_FACES && !ledToggle.checked);
    powerBtn.className = isOff ? 'power-icon-btn off' : 'power-icon-btn on';
}

function applyDeviceState(data) {
    if (data.photoIndex !== undefined) {
        const pIndex = parseInt(data.photoIndex, 10);
        if (!isNaN(pIndex) && pIndex >= 1 && pIndex <= TOTAL_FACES) {
            currentPhotoIndex = pIndex;
            updatePrismView();
        }
    }

    if (data.speed !== undefined) {
        const spd = parseInt(data.speed, 10);
        if (!isNaN(spd)) {
            speedSlider.value = spd;
            speedValue.textContent = spd;
        }
    }

    if (data.led !== undefined) {
        ledToggle.checked = data.led;
    }

    if (data.slideMode !== undefined) {
        slideToggle.checked = data.slideMode;
    }

    if (data.slideInterval !== undefined) {
        slideTime.value = data.slideInterval;
    }

    updatePowerBtnState();
    updateSlideTimeVisibility();
}

// Connection & Sync Setup
if (isDemoMode) {
    connectionStatus.querySelector('.text').textContent = 'Demo Mode';
    applyDeviceState({
        photoIndex: 1,
        speed: 20,
        led: true,
        slideMode: false,
        slideInterval: 60
    });
    hideSplash(600);
} else {
    const connectedRef = database.ref('.info/connected');
    connectedRef.on('value', (snap) => {
        if (snap.val() === true) {
            isConnected = true;
            checkAndHideSplash();
            connectionStatus.classList.add('connected');
            connectionStatus.querySelector('.text').textContent = 'Online';
        } else {
            isConnected = false;
            connectionStatus.classList.remove('connected');
            connectionStatus.querySelector('.text').textContent = 'Disconnected';
        }
    });

    deviceRef.on('value', (snapshot) => {
        const data = snapshot.val();
        if (data) {
            isUpdatingFromFirebase = true;
            applyDeviceState(data);
            isUpdatingFromFirebase = false;

            if (!hasInitialData) {
                hasInitialData = true;
                checkAndHideSplash();
            }
        }
    }, (error) => {
        console.error('Firebase read error:', error);
    });

    // Periodic fallback sync in case a realtime listener misses an update
    setInterval(() => {
        if (!isUpdatingFromFirebase) {
            deviceRef.get().then((snapshot) => {
                if (snapshot.exists()) {
                    isUpdatingFromFirebase = true;
                    applyDeviceState(snapshot.val());
                    isUpdatingFromFirebase = false;
                }
            });
        }
    }, 60000);
}

function updateFirebaseDevice(updates) {
    if (isDemoMode || isUpdatingFromFirebase) return;
    deviceRef.update(updates).catch(err => console.error('Update failed:', err));
}

// Event Listeners
prevBtn.addEventListener('click', (e) => {
    e.preventDefault();
    let newIndex = currentPhotoIndex - 1;
    if (newIndex < 1) newIndex = TOTAL_FACES;

    updateFirebaseDevice({ photoIndex: newIndex });
    currentPhotoIndex = newIndex;
    updatePrismView();
});

nextBtn.addEventListener('click', (e) => {
    e.preventDefault();
    let newIndex = currentPhotoIndex + 1;
    if (newIndex > TOTAL_FACES) newIndex = 1;

    updateFirebaseDevice({ photoIndex: newIndex });
    currentPhotoIndex = newIndex;
    updatePrismView();
});

let speedDebounceTimer;
speedSlider.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    speedValue.textContent = val;

    // Debounce RTDB writes while dragging the slider
    clearTimeout(speedDebounceTimer);
    speedDebounceTimer = setTimeout(() => {
        updateFirebaseDevice({ speed: val });
    }, 400);
});

ledToggle.addEventListener('change', (e) => {
    updateFirebaseDevice({ led: e.target.checked });
    updatePowerBtnState();
});

function updateSlideTimeVisibility() {
    const note = document.getElementById('slide-note');
    if (slideToggle.checked) {
        slideTime.disabled = false;
        slideTime.style.opacity = '1';
        slideTime.style.pointerEvents = 'auto';
        if (note) note.style.display = 'none';

        prevBtn.disabled = true;
        nextBtn.disabled = true;
        prevBtn.style.opacity = '0.3';
        nextBtn.style.opacity = '0.3';
        prevBtn.style.pointerEvents = 'none';
        nextBtn.style.pointerEvents = 'none';
    } else {
        slideTime.disabled = true;
        slideTime.style.opacity = '0.5';
        slideTime.style.pointerEvents = 'none';
        if (note) note.style.display = 'block';

        prevBtn.disabled = false;
        nextBtn.disabled = false;
        prevBtn.style.opacity = '1';
        nextBtn.style.opacity = '1';
        prevBtn.style.pointerEvents = 'auto';
        nextBtn.style.pointerEvents = 'auto';
    }
}

slideToggle.addEventListener('change', (e) => {
    updateFirebaseDevice({ slideMode: e.target.checked });
    updateSlideTimeVisibility();
});

slideTime.addEventListener('change', (e) => {
    updateFirebaseDevice({ slideInterval: parseInt(e.target.value, 10) });
});

powerBtn.addEventListener('click', (e) => {
    e.preventDefault();
    const isOff = (currentPhotoIndex === TOTAL_FACES && !ledToggle.checked);

    if (isOff) {
        updateFirebaseDevice({ photoIndex: 1, led: true });
        currentPhotoIndex = 1;
        ledToggle.checked = true;
    } else {
        updateFirebaseDevice({ photoIndex: TOTAL_FACES, led: false });
        currentPhotoIndex = TOTAL_FACES;
        ledToggle.checked = false;
    }

    updatePrismView();
});

// Settings Modal
settingsBtn.addEventListener('click', () => {
    settingsModal.classList.add('active');
});

settingsCloseBtn.addEventListener('click', () => {
    settingsModal.classList.remove('active');
});

calConfirmBtn.addEventListener('click', () => {
    calConfirmBtn.textContent = 'Calibrating...';
    calConfirmBtn.disabled = true;

    updateFirebaseDevice({ calibrate: true });

    if (isDemoMode) {
        currentPhotoIndex = 1;
        updatePrismView();
        setTimeout(() => {
            calConfirmBtn.textContent = 'Calibrate';
            calConfirmBtn.disabled = false;
            settingsModal.classList.remove('active');
        }, 1200);
    } else {
        setTimeout(() => {
            window.location.reload();
        }, 3000);
    }
});

// Prevent double-tap zoom on touch devices
let lastTouchEnd = 0;
document.addEventListener('touchend', (event) => {
    const now = Date.now();
    if (now - lastTouchEnd <= 300) {
        event.preventDefault();
    }
    lastTouchEnd = now;
}, false);

// Boot
initPrism();
