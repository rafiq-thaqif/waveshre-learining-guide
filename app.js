(() => {
  const $ = (s, root = document) => root.querySelector(s);
  const $$ = (s, root = document) => Array.from(root.querySelectorAll(s));

  const parts = {
    mcu: { group:'Controller', name:'ESP32-S3 module', internal:true, kicker:'MAIN CONTROLLER', description:'The ESP32-S3 is the controller that runs the application firmware. Waveshare documents a dual-core Xtensa LX7 processor up to 240 MHz with 2.4 GHz Wi-Fi and Bluetooth LE.', tags:['Dual-core LX7','Up to 240 MHz','Wi-Fi + BLE'], note:'Selecting this item opens a simplified 3D reconstruction of the PCB and its major components. It is an educational model, not an exact engineering CAD reproduction.' },
    di: { group:'Field I/O', name:'Digital inputs · DI1–DI8', kicker:'FIELD INPUTS', description:'Eight optocoupler-isolated digital inputs accept dry-contact or active-switch signals. The supplied practical example uses a push button on DI1.', tags:['8 channels','Optocoupler isolated','Dry contact / active switch'], note:'On a real device, DI states are read from the field wiring. A website cannot force a physical input ON.' },
    do: { group:'Field I/O', name:'Digital outputs · DO1–DO8', kicker:'FIELD OUTPUTS', description:'Eight optocoupler-isolated Darlington transistor outputs are controlled by firmware. Waveshare specifies sinking output current up to 500 mA per channel.', tags:['8 channels','Sinking transistor outputs','Up to 500 mA sink current'], note:'These are transistor outputs, not mechanical relay contacts. Verify the load and wiring against the official manual.' },
    power: { group:'Power', name:'DC power input · 7–36 V', kicker:'POWER INPUT', description:'The removable two-position terminal block provides the wide-range DC supply input. The manufacturer specifies 7–36 V DC, with USB-C and PoE also listed as power options.', tags:['7–36 V DC','Screw terminal','Polarity marked'], note:'Check polarity and the power source rating before energising the controller.' },
    rs485: { group:'Connectivity', name:'RS485 interface', kicker:'INDUSTRIAL COMMUNICATION', description:'The isolated RS485 interface exposes A, B and G terminals for compatible serial devices and Modbus RTU applications.', tags:['A / B / G','Isolated','Modbus RTU use cases'], note:'Check bus polarity, termination and topology for the devices being connected.' },
    can: { group:'Connectivity', name:'CAN interface', kicker:'INDUSTRIAL COMMUNICATION', description:'The board includes an isolated CAN interface with H, L and G terminals for compatible CAN networks.', tags:['H / L / G','Isolated CAN','CAN 2.0 use cases'], note:'CAN networks require suitable wiring and termination at the correct points.' },
    aux: { group:'Connectivity', name:'Auxiliary signal terminals', kicker:'GPIO / UART / I2C SIGNALS', description:'The eight-position terminal block is labelled IO1, IO0, RXD, TXD, SDA, SCL, GND and VCC on the board. It provides auxiliary digital, serial and I2C signals.', tags:['IO1 / IO0','RXD / TXD','SDA / SCL','GND / VCC'], note:'Check the official pinout and signal voltage before connecting external devices.' },
    usb: { group:'Connectivity', name:'USB Type-C', kicker:'PROGRAMMING & DEBUG', description:'USB-C is used for development power, firmware download and debugging. The website can use browser serial access on supported desktop browsers after the correct firmware protocol is installed.', tags:['USB-C','Firmware upload','Serial debug'], note:'The browser-based flasher is planned around a verified merged firmware image and Web Serial.' },
    ethernet: { group:'Connectivity', name:'Ethernet / PoE', kicker:'WIRED NETWORK', description:'The board uses a W5500 Ethernet controller for 10/100 Mbps networking and an IEEE 802.3af PoE module for compatible power-over-Ethernet installations.', tags:['W5500','10/100 Mbps','IEEE 802.3af PoE'], note:'A regular Ethernet switch does not necessarily provide PoE. Use compatible PoE equipment.' },
    antenna: { group:'Connectivity', name:'External antenna', kicker:'WIRELESS', description:'The external antenna supports the board’s Wi-Fi and Bluetooth radio functions.', tags:['External antenna','2.4 GHz Wi-Fi','Bluetooth LE'], note:'Keep the antenna attached and positioned as recommended by the manufacturer.' },
    buzzer: { group:'Controller', name:'Onboard buzzer', internal:true, kicker:'AUDIO FEEDBACK', description:'The board includes an onboard buzzer. Waveshare maps its control to GPIO46 in the interface table.', tags:['Onboard component','GPIO46','Audible feedback'], note:'Selecting this item opens the simplified 3D internal view and focuses on the buzzer. Its shape and position are represented for learning, not as a precision CAD part.' }
  };

  const componentGroups = [
    ['Controller', ['mcu', 'buzzer']],
    ['Field I/O', ['di', 'do']],
    ['Connectivity', ['ethernet', 'usb', 'rs485', 'can', 'aux', 'antenna']],
    ['Power', ['power']]
  ];

  const lessons = [
    {
      id:2, title:'Flash two LEDs', subtitle:'Use two outputs in sequence', original:'Flash two LEDs',
      intro:'Make two indicator lights take turns. On this industrial controller, the closest practical equivalent is to use DO1 and DO2 to control two correctly rated 24 V indicator lamps.',
      concept:'A program can switch multiple outputs in a timed sequence. The board’s DO channels are sinking transistor outputs, so use suitable industrial indicator lamps or a correctly designed driver circuit — not bare LEDs connected directly to the terminals.',
      steps:['Wire one compatible indicator lamp to DO1 and a second to DO2 using the appropriate supply and DO GND reference.','Install the lesson firmware using the browser flasher once the verified firmware package is available.','Run the sequence and observe DO1 and DO2 turn on alternately.'],
      note:'Adaptation: the original ESP32 lesson uses two LEDs on GPIO pins. This board exposes isolated industrial DO channels instead.', demo:'leds'
    },
    {
      id:3, title:'Guard the fridge', subtitle:'Detect a door opening with DI1', original:'Guard the fridge',
      intro:'A reed switch detects whether a door is open or closed. Wire it as a dry-contact input to DI1, then use the program to trigger an indicator or alarm output.',
      concept:'A reed switch is a magnetic contact. When the magnet moves away, the contact changes state. The controller reads that change through its optocoupler-isolated digital input.',
      steps:['Connect the reed switch to the DI1 input circuit using the board’s supported input wiring method.','Read DI1 in the firmware and decide what should count as an open door.','Use DO1 to activate a suitable warning lamp, or use the onboard buzzer for an alert.'],
      note:'Adaptation: the original lesson demonstrates a reed switch on a general-purpose ESP32 GPIO. Here it is connected to the industrial DI terminal; follow the Waveshare input wiring requirements.', demo:'reed'
    },
    {
      id:4, title:'Use Wi-Fi', subtitle:'Open a control page from a browser', original:'Use Wi-Fi',
      intro:'Give the controller network access and use a browser page to view input states or send output commands. This is where the AP and STA modes become useful.',
      concept:'In Access Point mode, the board creates its own Wi-Fi network. In Station mode, the board joins an existing 2.4 GHz network. Both can support a local web interface, depending on the firmware.',
      steps:['Choose AP for a direct laptop-to-board connection, or STA to join the lab router.','Configure the network details in the lesson firmware.','Open the board’s web interface and use the page to monitor DI states and control DO outputs.'],
      note:'The reference lesson uses a tiny /toggle web endpoint. For this controller, the website should control DO1–DO8 and display the actual DI1–DI8 values.', demo:'wifi'
    },
    {
      id:5, title:'Sound a siren', subtitle:'Use the onboard buzzer', original:'Sound a siren',
      intro:'Create an audible alert using the buzzer already fitted inside the Waveshare enclosure. The buzzer is a board feature, so this exercise does not need an external speaker.',
      concept:'A buzzer can be driven with a repeating on/off pattern or a tone sequence. The Waveshare interface table identifies GPIO46 as the buzzer control pin.',
      steps:['Use the board-specific buzzer function from the official demo package.','Create a short repeating alert pattern in firmware.','Trigger the siren from an input event, a web command or a lesson button.'],
      note:'The actual buzzer behaviour and driver calls must be taken from the official demo package; the browser preview below only illustrates the timing.', demo:'buzzer'
    },
    {
      id:6, title:'Build a mini piano', subtitle:'Eight inputs, eight notes', original:'Build a mini piano',
      intro:'Turn eight push buttons into a simple eight-note controller. Each button is wired to one of the isolated digital inputs; the onboard buzzer plays a different tone for each input.',
      concept:'The original ESP32 mini-piano lesson uses capacitive-touch GPIOs. Those touch pins are not the user-facing field terminals on this industrial board, so this adaptation uses DI1–DI8 instead.',
      steps:['Wire eight momentary push buttons to DI1–DI8 using the supported input circuit.','Map each input channel to a different note in the firmware.','Press the buttons and use the onboard buzzer to play a simple melody.'],
      note:'Adaptation: this uses external dry-contact buttons and the onboard buzzer, rather than direct capacitive-touch pads.', demo:'piano'
    }
  ];

  // Navigation
  const viewNames = ['home','meet','guide','lessons','reference'];
  function showView(name) {
    const target = viewNames.includes(name) ? name : 'home';
    $$('.view').forEach(view => view.classList.toggle('active', view.id === `view-${target}`));
    $$('.nav-link').forEach(button => button.classList.toggle('active', button.dataset.nav === target));
    history.replaceState(null, '', `#${target}`);
    $('#main-nav').classList.remove('open'); $('#menu-toggle').setAttribute('aria-expanded','false');
    window.dispatchEvent(new CustomEvent('board:resize'));
  }
  $$('[data-nav]').forEach(button => button.addEventListener('click', () => showView(button.dataset.nav)));
  $('#menu-toggle').addEventListener('click', () => {
    const nav = $('#main-nav'); nav.classList.toggle('open'); $('#menu-toggle').setAttribute('aria-expanded', nav.classList.contains('open') ? 'true' : 'false');
  });

  // Meet the Board: one expandable description lives directly below each
  // component name. Selecting a row also sends the matching camera focus.
  const list = $('#component-list');
  let selectedPart = null;
  let internalsShown = false;

  list.innerHTML = componentGroups.map(([group, ids]) => `
    <section class="component-group">
      <div class="component-group-label">${group}</div>
      ${ids.map(id => {
        const part = parts[id];
        return `
          <div class="component-item" data-component-item="${id}">
            <button class="component-button" type="button" data-part="${id}" aria-expanded="false" aria-controls="component-detail-${id}">
              <i class="component-dot" aria-hidden="true"></i>
              <span>${part.name}</span>
              <small aria-hidden="true">+</small>
            </button>
            <div class="component-detail" id="component-detail-${id}" hidden>
              <p class="eyebrow">${part.kicker}</p>
              <p class="component-description">${part.description}</p>
              <div class="detail-tags">${part.tags.map(tag => `<span>${tag}</span>`).join('')}</div>
              <div class="detail-note">${part.note}</div>
              ${part.internal ? '<p class="internal-view-note">Selecting this component opens the simplified 3D internal view automatically.</p>' : ''}
            </div>
          </div>`;
      }).join('')}
    </section>`).join('');

  function updateInternalsButton() {
    $('#meet-explode').textContent = internalsShown ? 'Hide internals' : 'Show internals';
  }

  function closeComponentDetails() {
    selectedPart = null;
    $$('[data-part]', list).forEach(button => {
      button.classList.remove('active');
      button.setAttribute('aria-expanded', 'false');
      const detail = document.getElementById(button.getAttribute('aria-controls'));
      if (detail) detail.hidden = true;
      const marker = button.querySelector('small');
      if (marker) marker.textContent = '+';
    });
  }

  function deselectSelectedPart() {
    if (!selectedPart) return;
    closeComponentDetails();
    internalsShown = false;
    updateInternalsButton();
    // board:reset restores the default camera and automatically resumes spin.
    window.dispatchEvent(new CustomEvent('board:reset'));
  }

  function renderPart(id, focus = false) {
    const part = parts[id];
    if (!part) return;
    selectedPart = id;
    $$('[data-part]', list).forEach(button => {
      const active = button.dataset.part === id;
      button.classList.toggle('active', active);
      button.setAttribute('aria-expanded', active ? 'true' : 'false');
      const detail = document.getElementById(button.getAttribute('aria-controls'));
      if (detail) detail.hidden = !active;
      const marker = button.querySelector('small');
      if (marker) marker.textContent = active ? '\u2212' : '+';
    });

    if (focus) {
      internalsShown = Boolean(part.internal);
      updateInternalsButton();
      window.dispatchEvent(new CustomEvent('board:focus', { detail: { id } }));
    }
  }

  list.addEventListener('click', event => {
    const button = event.target.closest('[data-part]');
    if (!button) return;
    const id = button.dataset.part;
    if (selectedPart === id) {
      deselectSelectedPart();
      return;
    }
    renderPart(id, true);
    button.closest('.component-item')?.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  });

  $('#meet-explode')?.addEventListener('click', () => {
    // Show/Hide Internals only toggles exterior transparency. It does not
    // select the ESP32-S3, change the expanded component, stop the spin, or
    // move the camera. Selecting an internal component in the index still
    // performs the separate zoom-and-highlight action via board:focus.
    internalsShown = !internalsShown;
    updateInternalsButton();
    window.dispatchEvent(new CustomEvent('board:internals', { detail: { show: internalsShown } }));
  });

  // Guide tabs
  $$('.guide-tab').forEach(tab => tab.addEventListener('click', () => {
    $$('.guide-tab').forEach(t => t.classList.toggle('active', t === tab));
    $$('.guide-pane').forEach(pane => pane.classList.toggle('active', pane.id === `guide-${tab.dataset.guide}`));
    window.dispatchEvent(new CustomEvent('board:resize'));
  }));

  // I/O demo and optional USB serial bridge.
  let di = Array(8).fill(false);
  let dout = Array(8).fill(false);
  let ioMode = 'demo';
  let serialPort = null;
  let serialReader = null;
  let serialWriter = null;
  let serialBuffer = '';
  let readLoopActive = false;

  function logSerial(line) {
    const log = $('#serial-log');
    if (log.textContent === 'Waiting for USB connection…') log.textContent = '';
    log.textContent += `${line}\n`;
    const lines = log.textContent.split('\n');
    if (lines.length > 18) log.textContent = lines.slice(-18).join('\n');
    log.scrollTop = log.scrollHeight;
  }
  function renderIO() {
    $('#di-grid').innerHTML = di.map((on,i) => `<div class="io-channel ${on?'on':''}"><i class="state-dot"></i><strong>DI${i+1}</strong><small>${on?'ACTIVE':'INACTIVE'}</small><button data-di="${i}" ${ioMode==='hardware'?'disabled':''}>${ioMode==='hardware'?'READ ONLY':(on?'Set OFF':'Set ON')}</button></div>`).join('');
    $('#do-grid').innerHTML = dout.map((on,i) => `<div class="io-channel ${on?'on':''}"><i class="state-dot"></i><strong>DO${i+1}</strong><small>${on?'ON':'OFF'}</small><button data-do="${i}" ${ioMode==='hardware'&&!serialPort?'disabled':''}>${on?'Switch OFF':'Switch ON'}</button></div>`).join('');
    $$('.mode-button').forEach(btn => btn.classList.toggle('active', btn.dataset.mode === ioMode));
  }
  $('#di-grid').addEventListener('click', event => {
    const button = event.target.closest('[data-di]'); if (!button || ioMode !== 'demo') return;
    const i = Number(button.dataset.di); di[i] = !di[i]; renderIO();
  });
  $('#do-grid').addEventListener('click', async event => {
    const button = event.target.closest('[data-do]'); if (!button) return;
    const i = Number(button.dataset.do); const next = !dout[i];
    if (ioMode === 'hardware') {
      if (!serialPort || !serialWriter) { logSerial('Connect the USB serial device first.'); return; }
      try { await serialWriter.write(new TextEncoder().encode(JSON.stringify({ cmd:'set_do', channel:i+1, state:next ? 1 : 0 }) + '\n')); }
      catch (err) { logSerial(`Command error: ${err.message}`); return; }
    }
    dout[i] = next; renderIO();
  });
  $$('.mode-button').forEach(button => button.addEventListener('click', () => {
    if (button.dataset.mode === 'hardware' && !serialPort) {
      $('#usb-note').textContent = 'Connect the board over USB first. Hardware mode requires companion firmware that reports DI/DO state and accepts output commands.';
      return;
    }
    ioMode = button.dataset.mode; renderIO();
  }));
  renderIO();

  function processSerialLine(line) {
    const clean = line.trim(); if (!clean) return;
    logSerial(clean);
    try {
      const data = JSON.parse(clean);
      if (Array.isArray(data.di) && data.di.length >= 8) di = data.di.slice(0,8).map(Boolean);
      if (Array.isArray(data.do) && data.do.length >= 8) dout = data.do.slice(0,8).map(Boolean);
      if (data.type === 'io' || (Array.isArray(data.di) && Array.isArray(data.do))) renderIO();
    } catch (_) { /* non-JSON serial log line */ }
  }

  async function connectSerial() {
    if (!('serial' in navigator)) {
      $('#usb-note').textContent = 'Web Serial is not available in this browser. Use Chrome or Edge on desktop, and open the site over HTTPS.';
      return;
    }
    try {
      serialPort = await navigator.serial.requestPort();
      await serialPort.open({ baudRate: 115200 });
      serialWriter = serialPort.writable.getWriter();
      $('#connection-state').classList.add('connected'); $('#connection-state').innerHTML = '<i></i> USB CONNECTED';
      $('#serial-status').textContent = 'CONNECTED'; $('#usb-connect').disabled = true; $('#usb-disconnect').disabled = false;
      $('#usb-note').textContent = 'USB serial connected at 115200 baud. The device firmware must support the web bridge protocol for live I/O updates.';
      logSerial('USB serial connected. Waiting for device messages…');
      ioMode = 'hardware'; renderIO();
      await serialWriter.write(new TextEncoder().encode('{"cmd":"get_state"}\n'));
      readLoopActive = true;
      const decoder = new TextDecoder();
      while (serialPort?.readable && readLoopActive) {
        serialReader = serialPort.readable.getReader();
        try {
          while (true) {
            const { value, done } = await serialReader.read();
            if (done) break;
            serialBuffer += decoder.decode(value, { stream: true });
            const chunks = serialBuffer.split(/\r?\n/); serialBuffer = chunks.pop() || '';
            chunks.forEach(processSerialLine);
          }
        } finally { serialReader.releaseLock(); serialReader = null; }
      }
    } catch (err) {
      if (err.name !== 'NotFoundError') logSerial(`USB connection failed: ${err.message}`);
      await disconnectSerial(false);
    }
  }
  async function disconnectSerial(updateNote = true) {
    readLoopActive = false;
    try { if (serialReader) await serialReader.cancel(); } catch (_) {}
    try { if (serialWriter) { serialWriter.releaseLock(); serialWriter = null; } } catch (_) {}
    try { if (serialPort) await serialPort.close(); } catch (_) {}
    serialPort = null; serialReader = null;
    $('#connection-state').classList.remove('connected'); $('#connection-state').innerHTML = '<i></i> DEMO MODE';
    $('#serial-status').textContent = 'DISCONNECTED'; $('#usb-connect').disabled = false; $('#usb-disconnect').disabled = true;
    ioMode = 'demo'; renderIO();
    if (updateNote) $('#usb-note').textContent = 'USB disconnected. Demo mode is active.';
  }
  $('#usb-connect').addEventListener('click', connectSerial);
  $('#usb-disconnect').addEventListener('click', () => disconnectSerial(true));


  // Wi-Fi STA provisioning. Credentials remain in page memory only and are
  // sent directly to the ESP32-S3 over USB serial; never log or persist them.
  const staSsidInput = $('#sta-ssid');
  const staPasswordInput = $('#sta-password');
  const staFlashButton = $('#sta-flash-button');
  const staBuildStatus = $('#sta-build-status');
  const staSendButton = $('#sta-send-config');
  const staCheckButton = $('#sta-check-ip');
  const staResult = $('#sta-connection-result');
  const staDashboardLink = $('#sta-dashboard-link');
  let staBuildReady = false;

  function utf8Length(value) { return new TextEncoder().encode(value).length; }
  function staCredentialsValid() {
    const ssid = staSsidInput?.value ?? '';
    const password = staPasswordInput?.value ?? '';
    const ssidLength = utf8Length(ssid);
    const passwordLength = utf8Length(password);
    return ssid.trim().length > 0 && ssidLength <= 32 && passwordLength >= 8 && passwordLength <= 63;
  }
  function updateStaControls() {
    if (staFlashButton) staFlashButton.disabled = !(staBuildReady && staCredentialsValid());
    if (staSendButton) staSendButton.disabled = !staCredentialsValid();
  }
  function setStaResult(message, state = '') {
    if (!staResult) return;
    staResult.textContent = message;
    staResult.classList.toggle('connected', state === 'connected');
    staResult.classList.toggle('error', state === 'error');
    if (staDashboardLink) staDashboardLink.hidden = true;
  }
  function hexEncodeUtf8(value) {
    return Array.from(new TextEncoder().encode(value), byte => byte.toString(16).padStart(2, '0')).join('');
  }
  function validIPv4(value) {
    const parts = String(value || '').split('.');
    return parts.length === 4 && parts.every(part => /^\d{1,3}$/.test(part) && Number(part) >= 0 && Number(part) <= 255);
  }
  async function openStaSerialPort() {
    if (!('serial' in navigator)) throw new Error('Web Serial is unavailable. Use Chrome or Edge on desktop over HTTPS.');
    if (serialPort) throw new Error('Disconnect the Local I/O USB connection first, then try again.');
    const port = await navigator.serial.requestPort();
    await port.open({ baudRate: 115200 });
    const reader = port.readable.getReader();
    const writer = port.writable.getWriter();
    return { port, reader, writer };
  }
  async function closeStaSerial(connection) {
    if (!connection) return;
    try { await connection.reader.cancel(); } catch (_) {}
    try { connection.reader.releaseLock(); } catch (_) {}
    try { connection.writer.releaseLock(); } catch (_) {}
    try { await connection.port.close(); } catch (_) {}
  }
  async function waitForStaJson(reader, predicate, timeoutMs = 9000) {
    const decoder = new TextDecoder();
    let buffer = '';
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
      const remaining = deadline - Date.now();
      const timeout = new Promise((_, reject) => setTimeout(() => reject(new Error('Timed out waiting for the Waveshare. Check the USB connection and try again.')), remaining));
      const result = await Promise.race([reader.read(), timeout]);
      if (result.done) throw new Error('The USB serial connection closed before the board replied.');
      buffer += decoder.decode(result.value, { stream: true });
      const lines = buffer.split(/\r?\n/);
      buffer = lines.pop() || '';
      for (const line of lines) {
        const clean = line.trim();
        if (!clean.startsWith('{')) continue;
        try {
          const data = JSON.parse(clean);
          if (predicate(data)) return data;
        } catch (_) { /* Ignore non-JSON diagnostic output. */ }
      }
    }
    throw new Error('Timed out waiting for the Waveshare. Check that STA firmware is installed and try again.');
  }

  async function loadStaBuildStatus() {
    if (!staBuildStatus) return;
    try {
      const response = await fetch(`./firmware/sta/build-status.json?v=${Date.now()}`, { cache: 'no-store' });
      if (!response.ok) throw new Error('STA build status is not available yet.');
      const status = await response.json();
      staBuildReady = status.ready === true;
      if (staBuildReady) {
        staBuildStatus.textContent = `STA firmware is ready${status.version ? ` (build ${status.version})` : ''}. Enter your Wi-Fi details, then install.`;
        staBuildStatus.classList.add('ready');
        staBuildStatus.classList.remove('error');
      } else {
        staBuildStatus.textContent = status.message || 'STA firmware is being built by GitHub Actions. Wait for the build to finish, then refresh this page.';
        staBuildStatus.classList.remove('ready');
        staBuildStatus.classList.toggle('error', status.failed === true);
      }
    } catch (error) {
      staBuildReady = false;
      staBuildStatus.textContent = 'STA firmware has not been built yet. After uploading this update, check GitHub Actions for “Build Wi-Fi STA firmware”.';
      staBuildStatus.classList.remove('ready');
    }
    updateStaControls();
  }

  staSsidInput?.addEventListener('input', updateStaControls);
  staPasswordInput?.addEventListener('input', updateStaControls);
  $('#sta-password-toggle')?.addEventListener('click', () => {
    if (!staPasswordInput) return;
    const show = staPasswordInput.type === 'password';
    staPasswordInput.type = show ? 'text' : 'password';
    $('#sta-password-toggle').textContent = show ? 'Hide' : 'Show';
  });

  staSendButton?.addEventListener('click', async () => {
    const ssid = staSsidInput?.value ?? '';
    const password = staPasswordInput?.value ?? '';
    if (!staCredentialsValid()) {
      setStaResult('Enter a network name (SSID, up to 32 UTF-8 bytes) and a Wi-Fi password between 8 and 63 UTF-8 bytes.', 'error');
      return;
    }
    let connection;
    staSendButton.disabled = true;
    setStaResult('Select the Waveshare USB serial device. Sending Wi-Fi settings…');
    try {
      connection = await openStaSerialPort();
      await new Promise(resolve => setTimeout(resolve, 900));
      const command = `STA_CONFIG|${hexEncodeUtf8(ssid)}|${hexEncodeUtf8(password)}\n`;
      await connection.writer.write(new TextEncoder().encode(command));
      const reply = await waitForStaJson(connection.reader, data => data.type === 'wifi_config_saved' || data.type === 'wifi_config_error', 8000);
      if (reply.type === 'wifi_config_error') throw new Error(reply.message || 'The board rejected the Wi-Fi settings.');
      setStaResult('Wi-Fi settings saved on the Waveshare. The board is restarting. Wait about 10–20 seconds, then use “Connect & Find Dashboard IP”.');
      // Clear the password immediately after the board acknowledges receipt.
      if (staPasswordInput) staPasswordInput.value = '';
      updateStaControls();
    } catch (error) {
      setStaResult(error.message || 'Could not send Wi-Fi settings.', 'error');
    } finally {
      await closeStaSerial(connection);
      updateStaControls();
    }
  });

  staCheckButton?.addEventListener('click', async () => {
    let connection;
    staCheckButton.disabled = true;
    setStaResult('Select the Waveshare USB serial device. Checking its Wi-Fi connection…');
    try {
      connection = await openStaSerialPort();
      await new Promise(resolve => setTimeout(resolve, 350));
      await connection.writer.write(new TextEncoder().encode('STA_STATUS\n'));
      const status = await waitForStaJson(connection.reader, data => data.type === 'wifi_status', 10000);
      if (status.status === 'connected' && validIPv4(status.ip)) {
        const url = `http://${status.ip}/`;
        setStaResult(`Connected successfully. Dashboard IP: ${status.ip}${status.hostname ? ` · Device: ${status.hostname}` : ''}`, 'connected');
        if (staDashboardLink) {
          staDashboardLink.href = url;
          staDashboardLink.hidden = false;
          staDashboardLink.textContent = `Open Waveshare Dashboard (${status.ip}) ↗`;
        }
      } else if (status.status === 'not_configured') {
        setStaResult('No Wi-Fi credentials are saved yet. Enter your SSID and password, then use “Connect & Send Wi-Fi Settings”.', 'error');
      } else {
        setStaResult('The Waveshare is not connected yet. Check the SSID, password, 2.4 GHz availability and router client-isolation settings, then try again.', 'error');
      }
    } catch (error) {
      setStaResult(error.message || 'Could not read the Waveshare network status.', 'error');
    } finally {
      await closeStaSerial(connection);
      staCheckButton.disabled = false;
    }
  });

  loadStaBuildStatus();

  // MQTT learning mode. Reuse the existing Web Serial helpers without changing STA.
  const mqttFlash = $('#mqtt-flash');
  const mqttBuild = $('#mqtt-build-status');
  const mqttSend = $('#mqtt-send');
  const mqttCheck = $('#mqtt-check');
  const mqttResult = $('#mqtt-result');
  const mqttDownload = $('#mqtt-download');
  const mqttIds = ['mqtt-ssid','mqtt-wifi-pass','mqtt-host','mqtt-port','mqtt-device','mqtt-user','mqtt-pass'];
  let mqttReady = false, mqttBusy = false;
  const mqttValues = () => mqttIds.map(id => $('#' + id).value);
  const byteLength = value => new TextEncoder().encode(value).length;
  const validDeviceId = value => /^[a-zA-Z0-9_-]{1,48}$/.test(value);
  const validMqttPort = value => /^\d+$/.test(value) && +value >= 1 && +value <= 65535;
  function mqttValid() {
    const [ssid, wifiPass, host, port, device, user, password] = mqttValues();
    return byteLength(ssid) > 0 && byteLength(ssid) <= 32 && (!wifiPass || (byteLength(wifiPass) >= 8 && byteLength(wifiPass) <= 63)) && validIPv4(host) && !/^(127|0)\./.test(host) && validMqttPort(port) && validDeviceId(device) && byteLength(user) <= 64 && byteLength(password) <= 128 && (!!user === !!password) && !mqttValues().some(v => v.includes('\0'));
  }
  function mqttControls() {
    mqttFlash.disabled = !mqttReady || mqttBusy;
    mqttSend.disabled = !mqttReady || mqttBusy || !mqttValid();
    mqttCheck.disabled = mqttBusy;
    mqttDownload.disabled = !validMqttPort($('#mqtt-port').value);
  }
  function mqttMessage(message, state = '') {
    mqttResult.textContent = message;
    mqttResult.classList.toggle('error', state === 'error');
    mqttResult.classList.toggle('connected', state === 'connected');
  }
  if (mqttFlash) {
    const boardDashboard = $('#mqtt-board-dashboard');
    const resetDashboard = () => { boardDashboard.removeAttribute('href'); boardDashboard.setAttribute('aria-disabled','true'); };
    resetDashboard();
    mqttIds.forEach(id => $('#' + id).addEventListener('input', mqttControls));
    mqttControls();
    (async () => {
      try {
        const res = await fetch('./firmware/mqtt/build-status.json?v=' + Date.now(), {cache:'no-store'});
        if (!res.ok) throw new Error('Build status unavailable');
        const status = await res.json();
        mqttReady = status.ready === true && status.version === '2.0.0';
        mqttBuild.textContent = mqttReady ? 'MQTT firmware is ready. Connect the board to install.' : ('Run Build MQTT firmware in GitHub Actions for version 2.0.0.');
      } catch (_) { mqttBuild.textContent = 'MQTT firmware build unavailable. Check GitHub Actions.'; }
      mqttBuild.classList.toggle('ready', mqttReady);
      mqttControls();
    })();
    mqttSend.addEventListener('click', async () => {
      if (mqttBusy || !mqttReady || !mqttValid()) return;
      const values = mqttValues(); let connection;
      mqttBusy = true; mqttControls(); resetDashboard(); mqttMessage('Select the Waveshare USB serial port.');
      try {
        connection = await openStaSerialPort();
        await new Promise(resolve => setTimeout(resolve, 350));
        await connection.writer.write(new TextEncoder().encode('MQTT_CONFIG_V2|' + values.map(hexEncodeUtf8).join('|') + '\n'));
        const response = await waitForStaJson(connection.reader, d => ['mqtt_config_saved','mqtt_config_error'].includes(d.type), 12000);
        if (response.type !== 'mqtt_config_saved' || response.version !== '2.0.0') throw new Error('The board rejected the settings. Check all fields.');
        $('#mqtt-wifi-pass').value = ''; $('#mqtt-pass').value = '';
        mqttMessage('Settings saved. The board is restarting. Check MQTT status after it rejoins Wi-Fi.');
      } catch (error) { mqttMessage(error.message || 'Could not send settings.', 'error'); }
      finally { await closeStaSerial(connection); mqttBusy = false; mqttControls(); }
    });
    mqttCheck.addEventListener('click', async () => {
      if (mqttBusy) return;
      let connection; mqttBusy = true; mqttControls(); resetDashboard(); mqttMessage('Select the Waveshare USB serial port.');
      try {
        connection = await openStaSerialPort();
        await new Promise(resolve => setTimeout(resolve, 350));
        await connection.writer.write(new TextEncoder().encode('MQTT_STATUS\n'));
        const d = await waitForStaJson(connection.reader, v => v.type === 'mqtt_status', 12000);
        if (d.version !== '2.0.0') throw new Error('Install the updated MQTT firmware (v2.0.0) first.');
        if (d.wifi && validIPv4(d.ip) && !/^(0|127)\./.test(d.ip)) { boardDashboard.href = 'http://' + d.ip; boardDashboard.removeAttribute('aria-disabled'); }
        if (validDeviceId(d.device)) { $('#mqtt-device').value = d.device; if (validMqttPort(String(d.port))) $('#mqtt-port').value = String(d.port); }
        const detail = `Wi-Fi: ${d.wifi ? 'connected (' + d.ip + ')' : 'not connected'} · MQTT: ${d.mqtt ? 'connected' : 'not connected (code ' + d.code + ')'} · Output expander: ${d.io ? 'ready' : 'error'}`;
        mqttMessage(detail + (d.mqtt ? '' : '. Check broker IP, port, credentials and firewall.'), d.wifi && d.mqtt && d.io ? 'connected' : 'error');
      } catch (error) { mqttMessage(error.message || 'Could not read MQTT status. Check that MQTT firmware is installed.', 'error'); }
      finally { await closeStaSerial(connection); mqttBusy = false; mqttControls(); }
    });
    mqttDownload.addEventListener('click', async () => {
      const port = $('#mqtt-port').value;
      if (!validMqttPort(port)) return;
      try {
        const res = await fetch('./node-red/aedes-example-flow.json', {cache:'no-store'});
        if (!res.ok) throw new Error('Flow template unavailable.');
        const nodes = await res.json();
        for (const node of nodes) {
          if (node.type === 'aedes broker') node.mqtt_port = Number(port);
          if (node.type === 'mqtt-broker') node.port = port;
        }
        const url = URL.createObjectURL(new Blob([JSON.stringify(nodes,null,2)], {type:'application/json'}));
        const link = document.createElement('a'); link.href = url; link.download = 'waveshare-aedes-example-flow.json'; document.body.append(link); link.click(); link.remove();
        setTimeout(() => URL.revokeObjectURL(url), 1000);
      } catch (error) { mqttMessage(error.message || 'Unable to generate flow.', 'error'); }
    });
  }



  // Company dashboard provisioning: same USB helpers as STA, distinct firmware protocol.
  const guiFlash = $('#gui-flash');
  if (guiFlash) {
    const fields = ['gui-ssid','gui-wifi-pass','gui-user','gui-login-pass'].map(id => $('#' + id));
    const send = $('#gui-send'), check = $('#gui-check'), build = $('#gui-build'), result = $('#gui-result'), link = $('#gui-link');
    let ready = false, busy = false;
    const values = () => fields.map(el => el.value);
    function valid() {
      const [ssid,wifi,user,password] = values();
      return !!ssid.trim() && utf8Length(ssid)<=32 && (!wifi || utf8Length(wifi)>=8 && utf8Length(wifi)<=63) && !!user.trim() && utf8Length(user)<=29 && utf8Length(password)>=8 && utf8Length(password)<=29 && !values().some(v=>v.includes('\0'));
    }
    function validationMessage(){
      const [ssid,wifi,user,password]=values();
      if(!ssid.trim()) return 'Enter your Wi-Fi network name (SSID).';
      if(utf8Length(ssid)>32) return 'The Wi-Fi SSID must be no more than 32 UTF-8 bytes.';
      if(wifi && (utf8Length(wifi)<8 || utf8Length(wifi)>63)) return 'Use a Wi-Fi password of 8–63 UTF-8 bytes, or leave it blank only for an open network.';
      if(!user.trim()) return 'Choose a dashboard username.';
      if(utf8Length(user)>29) return 'The dashboard username must be no more than 29 UTF-8 bytes.';
      if(utf8Length(password)<8 || utf8Length(password)>29) return 'Choose a dashboard password of 8–29 UTF-8 bytes.';
      return 'All four settings are valid. Connect the Waveshare by USB-C, then send the settings.';
    }
    function controls(){
      guiFlash.disabled=!ready||busy;
      // Sending settings must not depend on the static GitHub build-status file:
      // the learner may already have flashed the firmware even if Pages is stale.
      send.disabled=busy||!valid();
      check.disabled=busy;
      const help=$('#gui-send-help');
      if(help) help.textContent=validationMessage();
    }
    function message(text,state=''){result.textContent=text;result.classList.toggle('connected',state==='connected');result.classList.toggle('error',state==='error');link.hidden=true;link.removeAttribute('href');}
    fields.forEach(f=>f.addEventListener('input',controls));
    [['gui-wifi-toggle',fields[1]],['gui-login-toggle',fields[3]]].forEach(([id,el])=>$('#'+id).addEventListener('click',()=>{const show=el.type==='password';el.type=show?'text':'password';$('#'+id).textContent=show?'Hide':'Show';}));
    controls();
    (async()=>{try{const r=await fetch('./firmware/dashboard/build-status.json?v='+Date.now(),{cache:'no-store'});if(!r.ok)throw new Error();const d=await r.json();ready=d.ready===true&&d.version==='1.0.0';build.textContent=ready?'Company dashboard firmware is ready (v1.0.0).':(d.message||'Build the dashboard firmware first.');}catch(_){build.textContent='Dashboard firmware build unavailable. Check GitHub Actions.';}build.classList.toggle('ready',ready);controls();})();
    async function exchange(command,predicate){let connection;try{connection=await openStaSerialPort();await new Promise(r=>setTimeout(r,350));await connection.writer.write(new TextEncoder().encode(command+'\n'));return await waitForStaJson(connection.reader,predicate,15000);}catch(error){if((error.message||'').includes('STA firmware is installed'))throw new Error('No Company Dashboard firmware response. Confirm the dashboard firmware was flashed, reconnect the USB-C cable, and select the Waveshare serial port.');throw error;}finally{await closeStaSerial(connection);}}
    send.addEventListener('click',async()=>{if(busy||!valid())return;busy=true;controls();message('Select the Waveshare USB serial port.');try{const d=await exchange('GUI_CONFIG|'+values().map(hexEncodeUtf8).join('|'),v=>v.type==='gui_config_saved'||v.type==='gui_config_error');if(d.type!=='gui_config_saved'||d.version!=='1.0.0')throw new Error('Settings rejected. Check the fields and confirm the dashboard firmware finished installing.');fields[1].value='';fields[3].value='';fields[1].type='password';fields[3].type='password';$('#gui-wifi-toggle').textContent='Show';$('#gui-login-toggle').textContent='Show';message('Settings saved. The board is restarting. Allow around 30 seconds, then find its dashboard IP.');}catch(e){message(e.message||'Could not send dashboard settings.','error');}finally{busy=false;controls();}});
    check.addEventListener('click',async()=>{if(busy)return;busy=true;controls();message('Select the Waveshare USB serial port.');try{const d=await exchange('GUI_STATUS',v=>v.type==='gui_status');if(d.version!=='1.0.0')throw new Error('Install Company Dashboard firmware first.');if(!d.files)throw new Error('Dashboard filesystem is not ready. Try a clean flash with full erase.');if(!d.configured)throw new Error('Send Wi-Fi and dashboard settings first.');const ip=d.wifi?d.ip:d.ethernet?d.ethIp:'';if(!d.http||!validIPv4(ip)||/^(0|127)\./.test(ip))throw new Error('Dashboard not connected yet. Check Wi-Fi settings, wait for startup and try again.');message('Dashboard ready. '+(d.wifi?'Wi-Fi':'Ethernet')+' IP: '+ip,'connected');link.href='http://'+ip+'/';link.textContent='Open Company Dashboard ('+ip+') ↗';link.hidden=false;}catch(e){message(e.message||'Could not read dashboard status.','error');}finally{busy=false;controls();}});
  }

  // Lessons 2-6 from the reference learning sequence, adapted to this industrial board.
  let currentLesson = 0;
  const lessonIndex = $('#lesson-index');
  lessonIndex.innerHTML = `<div class="lesson-index-title">LEARNING PATH · LESSONS 2–6</div>${lessons.map((lesson,i)=>`<button data-lesson="${i}" class="${i===0?'active':''}"><span class="lesson-num">${lesson.id}</span><span><strong>${lesson.title}</strong><small>${lesson.subtitle}</small></span></button>`).join('')}`;

  function lessonDemo(lesson) {
    if (lesson.demo === 'leds') return `<div class="lesson-demo"><p class="eyebrow">OUTPUT PREVIEW</p><h3>Two outputs, alternating</h3><div class="demo-led-row"><i class="demo-led" id="lesson-led-1"></i><i class="demo-led" id="lesson-led-2"></i></div><button class="demo-button" data-demo-action="alternate">Run sequence</button><p id="lesson-demo-note">Try the two simulated indicators.</p></div>`;
    if (lesson.demo === 'reed') return `<div class="lesson-demo"><p class="eyebrow">INPUT PREVIEW</p><h3>Fridge door contact</h3><button class="demo-button" data-demo-action="reed">Toggle reed switch</button><p id="lesson-demo-note">Door closed · DI1 inactive</p><div class="demo-led-row"><i class="demo-led" id="lesson-alarm-led"></i></div></div>`;
    if (lesson.demo === 'wifi') return `<div class="lesson-demo"><p class="eyebrow">NETWORK PREVIEW</p><h3>Choose a connection mode</h3><div class="demo-led-row"><button class="demo-button" data-demo-action="ap">Access Point</button><button class="demo-button" data-demo-action="sta">Station</button></div><p id="lesson-demo-note">Select a mode to see how the board connects.</p></div>`;
    if (lesson.demo === 'buzzer') return `<div class="lesson-demo"><p class="eyebrow">BUZZER PREVIEW</p><h3>Onboard alert</h3><div class="demo-led-row"><i class="demo-led" id="lesson-buzzer-led"></i></div><button class="demo-button" data-demo-action="buzzer">Trigger alert pattern</button><p id="lesson-demo-note">The preview animates the buzzer state; actual sound requires lesson firmware.</p></div>`;
    return `<div class="lesson-demo"><p class="eyebrow">INPUT PREVIEW</p><h3>Eight-button mini piano</h3><div class="piano-keys">${Array.from({length:8},(_,i)=>`<button class="demo-button piano-key" data-note="${i}">${i+1}</button>`).join('')}</div><p id="lesson-demo-note">Press a key to hear a simple browser tone. Hardware version uses DI1–DI8 and the onboard buzzer.</p></div>`;
  }

  function renderLesson(index) {
    currentLesson = Math.max(0, Math.min(lessons.length - 1, index));
    const lesson = lessons[currentLesson];
    $$('.lesson-index button').forEach(btn => btn.classList.toggle('active', Number(btn.dataset.lesson) === currentLesson));
    $('#lesson-view').innerHTML = `<p class="eyebrow">LESSON ${lesson.id} · ADAPTED FOR WAVESHARE 8DI / 8DO</p><h2>${lesson.title}</h2><p class="lesson-intro">${lesson.intro}</p><div class="lesson-body-grid"><div class="lesson-section"><h3>What you'll learn</h3><p>${lesson.concept}</p><h3>Steps</h3><ul>${lesson.steps.map(step=>`<li>${step}</li>`).join('')}</ul><div class="info-callout"><strong>Board-specific note:</strong> ${lesson.note}</div></div>${lessonDemo(lesson)}</div><div class="lesson-footer"><small>Lesson ${currentLesson+1} of ${lessons.length} · Original lesson theme: “${lesson.original}”</small><div><button id="lesson-prev" ${currentLesson===0?'disabled':''}>← Previous</button> <button class="primary" id="lesson-next">${currentLesson===lessons.length-1?'Finish':'Next lesson →'}</button></div></div>`;
    $('#lesson-prev').addEventListener('click', () => renderLesson(currentLesson - 1));
    $('#lesson-next').addEventListener('click', () => renderLesson(currentLesson === lessons.length - 1 ? 0 : currentLesson + 1));
  }
  lessonIndex.addEventListener('click', event => { const btn = event.target.closest('[data-lesson]'); if (btn) renderLesson(Number(btn.dataset.lesson)); });
  $('#lesson-view').addEventListener('click', event => {
    const action = event.target.closest('[data-demo-action]')?.dataset.demoAction;
    if (action === 'alternate') {
      const a = $('#lesson-led-1'); const b = $('#lesson-led-2'); let count = 0;
      const timer = setInterval(() => { a.classList.toggle('lit', count % 2 === 0); b.classList.toggle('lit', count % 2 === 1); count++; if (count >= 8) clearInterval(timer); }, 420);
      $('#lesson-demo-note').textContent = 'DO1 and DO2 are alternating in this browser preview.';
    }
    if (action === 'reed') {
      const on = !$('#lesson-alarm-led').classList.contains('lit'); $('#lesson-alarm-led').classList.toggle('lit', on); $('#lesson-demo-note').textContent = on ? 'Door open · DI1 active · alert output requested.' : 'Door closed · DI1 inactive.';
    }
    if (action === 'ap') $('#lesson-demo-note').textContent = 'AP mode: the board creates a Wi-Fi hotspot. Your laptop connects directly to it.';
    if (action === 'sta') $('#lesson-demo-note').textContent = 'STA mode: the board joins the lab router. Your laptop and board share the same network.';
    if (action === 'buzzer') {
      const led = $('#lesson-buzzer-led'); led.classList.add('lit'); $('#lesson-demo-note').textContent = 'Alert pattern preview active. The real board uses its onboard buzzer.'; setTimeout(()=>led.classList.remove('lit'),1800);
    }
  });
  $('#lesson-view').addEventListener('click', event => {
    const key = event.target.closest('[data-note]'); if (!key) return;
    const frequencies = [262,294,330,349,392,440,494,523];
    try { const AudioCtx = window.AudioContext || window.webkitAudioContext; const ctx = new AudioCtx(); const osc = ctx.createOscillator(); const gain = ctx.createGain(); osc.type='sine'; osc.frequency.value=frequencies[Number(key.dataset.note)]; gain.gain.value=0.06; osc.connect(gain); gain.connect(ctx.destination); osc.start(); osc.stop(ctx.currentTime+0.22); osc.onended=()=>ctx.close(); } catch (_) {}
    key.style.background = '#eaf4ff'; setTimeout(()=>key.style.background='',220);
  });
  renderLesson(0);

  const initial = location.hash.replace('#',''); showView(initial || 'home');
})();
