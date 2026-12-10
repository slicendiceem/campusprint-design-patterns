// CampusPrint UI. It renders forms and shows what the C++ backend returns.
// It never calculates prices or discounts, decides supported formats, or authorises job
// transitions: every one of those decisions is made by the backend.
'use strict';

const state = {
  boot: null,
  pricing: null,
  customerId: null,
  document: null,
  quote: null,
  view: 'new-job',
  events: [],
  lastSequence: 0,
  currentDemo: null,
};

// ---------- helpers ----------

const $ = (id) => document.getElementById(id);

function el(tag, props = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (value === undefined || value === null || value === false) continue;
    if (key === 'class') node.className = value;
    else if (key === 'text') node.textContent = value;
    else if (key.startsWith('on')) node.addEventListener(key.slice(2), value);
    else node.setAttribute(key, value === true ? '' : value);
  }
  for (const child of children.flat(Infinity)) {
    if (child === null || child === undefined || child === false) continue;
    node.append(child instanceof Node ? child : document.createTextNode(String(child)));
  }
  return node;
}

const units = (amount) => `${Number(amount).toLocaleString('en-US')} units`;
const jobNo = (id) => `#${String(id).padStart(4, '0')}`;
const stamp = (status) => el('span', { class: `stamp s-${status.toLowerCase()}`, text: status });

function storageGet(key) {
  try { return window.localStorage.getItem(key); } catch { return null; }
}
function storageSet(key, value) {
  try { window.localStorage.setItem(key, value); } catch { /* storage unavailable: fine */ }
}

async function api(method, path, body) {
  const options = { method, headers: {} };
  if (body !== undefined) {
    options.headers['Content-Type'] = 'application/json';
    options.body = JSON.stringify(body);
  }
  const response = await fetch(path, options);
  let data = null;
  try { data = await response.json(); } catch { /* non-JSON body */ }
  if (!response.ok) throw new Error((data && data.error) || `Request failed (${response.status})`);
  return data;
}

function showBanner(message, ok = false) {
  const banner = $('banner');
  banner.textContent = message;
  banner.classList.toggle('ok', ok);
  banner.hidden = false;
}
function clearBanner() { $('banner').hidden = true; }

function toast(message) {
  const node = el('div', { class: 'toast', text: message });
  $('toasts').append(node);
  setTimeout(() => node.remove(), 4500);
}

async function attempt(action) {
  clearBanner();
  try {
    await action();
  } catch (error) {
    showBanner(error.message);
  }
}

function bytesToBase64(buffer) {
  const bytes = new Uint8Array(buffer);
  let binary = '';
  const chunk = 0x8000;
  for (let i = 0; i < bytes.length; i += chunk) {
    binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk));
  }
  return btoa(binary);
}

const customer = () => state.boot.customers.find((c) => c.id === state.customerId);
const subscriberLabel = (key) => (state.boot.subscribers.find((s) => s.key === key) || { label: key }).label;

// ---------- navigation ----------

function setView(view) {
  state.view = view;
  storageSet('campusprint.view', view);
  for (const tab of document.querySelectorAll('[role="tab"]')) {
    tab.setAttribute('aria-selected', String(tab.dataset.view === view));
  }
  for (const section of document.querySelectorAll('.view')) {
    section.hidden = section.id !== `view-${view}`;
  }
  clearBanner();
  refreshView();
}

function refreshView() {
  if (state.view === 'my-jobs') return refreshMyJobs();
  if (state.view === 'operator') return refreshOperator();
  return Promise.resolve();
}

// ---------- identity ----------

function renderCategoryNote() {
  const c = customer();
  const policyKey = state.pricing.assignments[c.category];
  const policy = state.pricing.strategies.find((s) => s.key === policyKey);
  $('category-note').textContent =
    `Pricing category: ${c.category}, from ${c.name}'s account record. Current policy: ${policy ? policy.label : policyKey}.`;
}

function selectCustomer(id) {
  state.customerId = id;
  storageSet('campusprint.customer', id);
  invalidateQuote();
  renderCategoryNote();
  renderCustomerFeed();
  refreshView();
}

// ---------- new job ----------

function invalidateQuote() {
  state.quote = null;
  $('quote-empty').hidden = false;
  $('quote-body').hidden = true;
}

function renderDocument() {
  const card = $('document-card');
  const d = state.document;
  card.hidden = !d;
  $('get-quote').disabled = !d;
  if (!d) return;
  card.replaceChildren(
    el('strong', { text: d.name }),
    el('div', { class: 'meta' },
      el('span', { text: d.format }),
      el('span', { text: `${d.pages} ${d.pages === 1 ? 'page' : 'pages'}` }),
      el('span', { text: `${d.workflow} → ${d.product}` })),
    el('pre', { text: d.preview }),
  );
}

async function uploadDocument(fileName, contentBase64) {
  invalidateQuote();
  state.document = null;
  renderDocument();
  await attempt(async () => {
    state.document = await api('POST', '/api/documents', { fileName, contentBase64 });
    renderDocument();
  });
}

function selectedExtras() {
  return [...document.querySelectorAll('#extras input:checked')].map((input) => input.value);
}

async function getQuote() {
  await attempt(async () => {
    const copiesText = $('copies').value.trim();
    // Usability check only; the backend enforces the real rule.
    if (!/^\d+$/.test(copiesText)) throw new Error('Copies must be a whole number.');
    const copies = Number(copiesText);
    state.quote = await api('POST', '/api/quotes', {
      documentId: state.document.id,
      customerId: state.customerId,
      copies,
      extras: selectedExtras(),
    });
    renderQuote();
  });
}

function renderQuote() {
  const q = state.quote;
  $('quote-empty').hidden = Boolean(q);
  $('quote-body').hidden = !q;
  if (!q) return;
  $('q-number').textContent = `Q-${String(q.id).padStart(4, '0')}`;
  $('q-document').textContent = q.documentName;
  $('q-pages').textContent = q.pages;
  $('q-copies').textContent = q.copies;
  $('q-description').textContent = q.description;
  $('q-items').replaceChildren(...q.lineItems.map((item) =>
    el('tr', {}, el('td', {}, item.label, el('span', { class: 'detail', text: item.detail })),
      el('td', { text: units(item.amount) }))));
  $('q-subtotal').textContent = units(q.subtotal);
  $('q-pricing').textContent = q.pricingName;
  $('q-discount').textContent = q.discount ? `−${units(q.discount)}` : units(0);
  $('q-total').textContent = units(q.total);
  $('q-trace').replaceChildren(...q.trace.map((line) => el('li', { text: line })));
  $('submit-job').disabled = false;
  $('quote-card').scrollIntoView({ behavior: 'smooth', block: 'nearest' });
}

async function submitJob() {
  $('submit-job').disabled = true;
  await attempt(async () => {
    const job = await api('POST', '/api/jobs', { quoteId: state.quote.id });
    invalidateQuote();
    showBanner(`Job ${jobNo(job.id)} is in the print queue: ${job.description}, ${units(job.total)}. Track it under My jobs.`, true);
  });
  $('submit-job').disabled = false;
}

// ---------- jobs tables ----------

function subscriberChips(job) {
  return el('div', { class: 'chips' }, state.boot.subscribers.map((s) => {
    const on = job.subscribers.includes(s.key);
    return el('button', {
      class: 'chip',
      'aria-pressed': String(on),
      title: `${on ? 'Unsubscribe' : 'Subscribe'} ${s.className}`,
      text: s.label,
      onclick: () => attempt(async () => {
        await api('POST', `/api/jobs/${job.id}/subscriptions`, { subscriber: s.key, subscribed: !on });
        await refreshView();
      }),
    });
  }));
}

function jobsTable(jobs, { showCustomer }) {
  if (!jobs.length) return el('p', { class: 'empty', text: 'No jobs yet.' });
  const head = ['Job', showCustomer && 'Customer', 'Document', 'Copies', 'Total', 'Status'].filter(Boolean);
  return el('div', { class: 'table-wrap' }, el('table', { class: 'ledger' },
    el('thead', {}, el('tr', {}, head.map((h) => el('th', { class: h === 'Total' || h === 'Copies' ? 'num' : null, text: h })))),
    el('tbody', {}, jobs.map((job) => [
      el('tr', { class: 'job' },
        el('td', { class: 'jobno', text: jobNo(job.id) }),
        showCustomer && el('td', { text: job.customerName }),
        el('td', {}, job.documentName, el('div', { class: 'muted small', text: job.description })),
        el('td', { class: 'num', text: job.copies }),
        el('td', { class: 'num', text: units(job.total) }),
        el('td', {}, stamp(job.status))),
      el('tr', { class: 'consumers' },
        el('td', { colspan: String(head.length) }, el('span', { class: 'label', text: 'Status consumers' }), subscriberChips(job))),
    ]))));
}

async function refreshMyJobs() {
  try {
    const { jobs } = await api('GET', `/api/jobs?customerId=${encodeURIComponent(state.customerId)}`);
    $('my-jobs-table').replaceChildren(jobsTable(jobs.slice().reverse(), { showCustomer: false }));
  } catch (error) {
    showBanner(error.message);
  }
}

// ---------- feeds ----------

function feedItem(event) {
  return el('li', {}, el('span', { class: 'time', text: event.timestamp.slice(11) }), event.message);
}

function renderCustomerFeed() {
  const channel = `customer:${state.customerId}`;
  const items = state.events.filter((e) => e.channel === channel).reverse();
  $('customer-feed').replaceChildren(...(items.length ? items.map(feedItem) : [el('li', { class: 'empty', text: 'No notifications yet.' })]));
}

function renderOperatorFeed() {
  const items = state.events.filter((e) => e.channel === 'operator').reverse();
  $('operator-feed').replaceChildren(...(items.length ? items.map(feedItem) : [el('li', { class: 'empty', text: 'No events yet.' })]));
}

async function poll(initial = false) {
  try {
    const data = await api('GET', `/api/events?since=${state.lastSequence}`);
    $('live-indicator').className = 'live on';
    $('live-indicator').textContent = 'live';
    state.lastSequence = data.latest;
    if (!data.events.length) return;
    state.events.push(...data.events);
    if (state.events.length > 400) state.events.splice(0, state.events.length - 400);
    if (!initial) {
      for (const event of data.events) {
        if (event.channel === `customer:${state.customerId}`) toast(event.message);
      }
      await refreshView();
    }
    renderCustomerFeed();
    renderOperatorFeed();
  } catch {
    $('live-indicator').className = 'live off';
    $('live-indicator').textContent = 'backend unreachable';
  }
}

// ---------- operator ----------

function renderPrinting(job) {
  const holder = $('printing-card');
  if (!job) {
    holder.replaceChildren();
    return;
  }
  const finish = (outcome) => attempt(async () => {
    await api('POST', `/api/jobs/${job.id}/finish`, { outcome });
    await refreshOperator();
  });
  holder.replaceChildren(el('div', { class: 'press' },
    el('div', { class: 'press-title', text: `On the press: ${jobNo(job.id)}` }),
    el('div', { class: 'press-detail', text: `${job.customerName} · ${job.documentName} · ${job.copies} × ${job.pages} pages · ${job.description}` }),
    el('div', { class: 'rollers', 'aria-hidden': 'true' }),
    el('div', { class: 'row' },
      el('button', { class: 'btn primary', text: 'Mark completed', onclick: () => finish('Completed') }),
      el('button', { class: 'btn ghost danger', text: 'Mark failed', onclick: () => finish('Failed') }))));
}

function renderPricing() {
  const rows = Object.entries(state.pricing.assignments).map(([category, key]) =>
    el('tr', {},
      el('td', { text: category }),
      el('td', {}, el('select', {
        'aria-label': `Pricing policy for ${category}`,
        onchange: (event) => attempt(async () => {
          state.pricing = await api('POST', '/api/pricing', { category, strategy: event.target.value });
          renderPricing();
          renderCategoryNote();
          toast(`${category} now uses ${event.target.selectedOptions[0].textContent}`);
        }),
      }, state.pricing.strategies.map((s) => el('option', { value: s.key, selected: s.key === key, text: s.label }))))));
  $('pricing-table').replaceChildren(el('table', { class: 'ledger' },
    el('thead', {}, el('tr', {}, el('th', { text: 'Category' }), el('th', { text: 'Policy (PricingStrategy)' }))),
    el('tbody', {}, rows)));
}

function renderDashboard(d) {
  const counter = (value, label, hot) => el('div', { class: hot ? 'counter hot' : 'counter' },
    el('b', { text: value }), el('span', { text: label }));
  $('dashboard').replaceChildren(
    counter(d.started, 'Started'), counter(d.printingNow, 'On the press', d.printingNow > 0),
    counter(d.completed, 'Completed'), counter(d.failed, 'Failed'));
}

function renderActivity(entries) {
  const items = entries.slice().reverse().map((e) =>
    el('li', {}, el('span', { class: 'time', text: e.timestamp.slice(11) }), `${jobNo(e.jobId)}  ${e.previous} → ${e.status}`));
  $('activity-log').replaceChildren(...(items.length ? items : [el('li', { class: 'empty', text: 'Nothing logged yet.' })]));
}

async function refreshOperator() {
  try {
    const [queue, all, dashboard, activity, pricing] = await Promise.all([
      api('GET', '/api/queue'), api('GET', '/api/jobs'), api('GET', '/api/dashboard'),
      api('GET', '/api/activity'), api('GET', '/api/pricing'),
    ]);
    state.pricing = pricing;
    renderPrinting(all.jobs.find((j) => j.id === queue.printingJobId));
    $('queue-table').replaceChildren(...(queue.pending.length
      ? queue.pending.map((job, index) => el('div', { class: index === 0 ? 'ticket next' : 'ticket' },
        el('div', { class: 'stub' }, el('b', { text: jobNo(job.id) }), el('span', { text: index === 0 ? 'next up' : `position ${index + 1}` })),
        el('div', { class: 'body' },
          el('span', { class: 'who', text: job.customerName }),
          el('span', { class: 'what', text: `${job.documentName} · ${job.copies} × ${job.pages} pages · ${job.description}` }),
          el('span', { class: 'price', text: units(job.total) }))))
      : [el('p', { class: 'empty', text: 'The queue is empty.' })]));
    $('all-jobs-table').replaceChildren(jobsTable(all.jobs.slice().reverse(), { showCustomer: true }));
    renderDashboard(dashboard);
    renderActivity(activity.entries);
    renderPricing();
    renderOperatorFeed();
  } catch (error) {
    showBanner(error.message);
  }
}

async function processNext() {
  await attempt(async () => {
    const { job } = await api('POST', '/api/queue/next');
    if (!job) showBanner('The queue is empty.', true);
    await refreshOperator();
  });
}

// ---------- demonstrations ----------

function renderDemoList() {
  $('demo-list').replaceChildren(...state.boot.demos.map((demo) => el('button', {
    class: 'demo',
    'aria-current': String(state.currentDemo === demo.id),
    onclick: () => runDemo(demo.id),
  }, el('span', { class: 'pattern', text: demo.pattern }), el('span', { class: 'title', text: demo.title }),
  el('span', { class: 'cr', text: `Change request: ${demo.changeRequest}` }))));
}

async function runDemo(id) {
  state.currentDemo = id;
  renderDemoList();
  await attempt(async () => {
    const r = await api('POST', `/api/demos/${id}/run`);
    $('demo-title').textContent = `${r.pattern}: ${r.title}`;
    $('demo-problem').textContent = r.problem;
    $('demo-change').textContent = r.changeRequest;
    const list = (items) => items.map((line) => el('li', { text: line }));
    $('demo-legacy').replaceChildren(...list(r.legacyLog));
    $('demo-refactored').replaceChildren(...list(r.refactoredLog));
    $('demo-legacy-changes').replaceChildren(...list(r.legacyChanges));
    $('demo-refactored-changes').replaceChildren(...list(r.refactoredChanges));
    $('demo-result').hidden = false;
    if (id === 'singleton') toast('The Singleton demo queued a 1-page job for the guest visitor. Process it on the Operator queue screen.');
  });
}

// ---------- startup ----------

function renderStaticControls() {
  const boot = state.boot;
  $('customer-select').replaceChildren(...boot.customers.map((c) =>
    el('option', { value: c.id, text: `${c.name} (${c.category}, ${c.id})` })));
  $('sample-select').replaceChildren(...boot.samples.map((s, i) => el('option', { value: String(i), text: s.name })));
  $('sample-note').textContent = boot.samples[0] ? boot.samples[0].note : '';
  $('copies').max = String(boot.limits.maxCopies);

  const labelOf = (key) => (boot.extras.find((e) => e.key === key) || { label: key }).label;
  $('extras').replaceChildren(...boot.extras.map((extra) => el('label', { class: 'extra' },
    el('input', { type: 'checkbox', value: extra.key, onchange: invalidateQuote }),
    el('span', {}, el('strong', { text: extra.label }), ' ',
      el('span', { class: 'price', text: `${extra.priceNote}${extra.incompatibleWith.length ? `; not with ${extra.incompatibleWith.map(labelOf).join(', ')}` : ''}` })))));
  $('file-input').accept = boot.extensions.map((ext) => `.${ext}`).join(',');
  renderDemoList();
}

async function start() {
  try {
    state.boot = await api('GET', '/api/bootstrap');
  } catch (error) {
    showBanner(`Cannot reach the CampusPrint backend: ${error.message}`);
    $('live-indicator').className = 'live off';
    return;
  }
  state.pricing = state.boot.pricing;
  renderStaticControls();

  const savedCustomer = storageGet('campusprint.customer');
  state.customerId = state.boot.customers.some((c) => c.id === savedCustomer) ? savedCustomer : state.boot.customers[0].id;
  $('customer-select').value = state.customerId;
  renderCategoryNote();

  $('customer-select').addEventListener('change', (event) => selectCustomer(event.target.value));
  $('sample-select').addEventListener('change', (event) => {
    $('sample-note').textContent = state.boot.samples[Number(event.target.value)].note;
  });
  $('use-sample').addEventListener('click', () => {
    const sample = state.boot.samples[Number($('sample-select').value)];
    $('file-input').value = '';
    $('dz-sub').textContent = 'or drop it here';
    uploadDocument(sample.name, sample.contentBase64);
  });
  $('file-input').addEventListener('change', async (event) => {
    const file = event.target.files[0];
    if (!file) return;
    $('dz-sub').textContent = file.name;
    uploadDocument(file.name, bytesToBase64(await file.arrayBuffer()));
  });
  $('copies').addEventListener('input', invalidateQuote);
  for (const button of document.querySelectorAll('.stepper-btn')) {
    button.addEventListener('click', () => {
      const current = Number.parseInt($('copies').value, 10);
      const next = (Number.isFinite(current) ? current : 1) + Number(button.dataset.step);
      $('copies').value = String(Math.max(1, Math.min(state.boot.limits.maxCopies, next)));
      invalidateQuote();
    });
  }
  $('get-quote').addEventListener('click', getQuote);
  $('submit-job').addEventListener('click', submitJob);
  $('process-next').addEventListener('click', processNext);
  for (const tab of document.querySelectorAll('[role="tab"]')) {
    tab.addEventListener('click', () => setView(tab.dataset.view));
  }

  await poll(true);
  const savedView = storageGet('campusprint.view');
  setView(['new-job', 'my-jobs', 'operator', 'demos'].includes(savedView) ? savedView : 'new-job');
  setInterval(() => poll(false), 1500);
}

start();
