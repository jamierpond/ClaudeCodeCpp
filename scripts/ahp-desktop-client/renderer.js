// The window's page. Everything below the UI is Microsoft's TypeScript AHP
// client: AhpClient, WebSocketTransport and the reference reducers.

import { chatReducer, rootReducer, sessionReducer } from '@microsoft/agent-host-protocol';
import { AhpClient } from '@microsoft/agent-host-protocol/client';
import { WebSocketTransport } from '@microsoft/agent-host-protocol/ws';

const hostUrl = new URLSearchParams(location.search).get('host');
const listPageSize = 200;
const listRefreshMs = 15_000;
const statusActivityMask = 31;
const statusInputNeeded = 24;
const statusInProgress = 8;
const statusError = 2;

const elements = Object.fromEntries(
  ['sessions', 'filter', 'connection', 'header', 'conversation', 'notice', 'composer', 'prompt', 'send', 'cancel',
    'new-session', 'new-session-dialog', 'new-session-form', 'new-folder', 'new-prompt', 'choose-folder']
    .map(id => [id, document.getElementById(id)]));

let client;
const rows = new Map();
const states = new Map();
let selected;
let nextTurnNumber = 1;

// ---- small helpers ----------------------------------------------------------

function make(tag, className, text) {
  const element = document.createElement(tag);
  if (className) element.className = className;
  if (text !== undefined) element.textContent = text;
  return element;
}

function readText(value) {
  if (value === undefined || value === null) return '';
  return typeof value === 'string' ? value : value.markdown ?? '';
}

function describeStatus(status) {
  const activity = (status ?? 1) & statusActivityMask;
  if (activity === statusInputNeeded) return { className: 'input', label: '! needs input' };
  if (activity === statusInProgress) return { className: 'busy', label: '▶ working' };
  if (activity === statusError) return { className: 'error', label: '✕ error' };
  return { className: 'idle', label: '○ idle' };
}

function describeWhere(row) {
  const claude = row._meta?.claudeCode ?? {};
  if (!claude.isRunning) return 'not running';
  if (claude.runningIn === 'host') return 'driven here';
  return `running: ${claude.runningIn ?? 'elsewhere'}`;
}

function describeAge(timestamp) {
  const seconds = Math.max(0, (Date.now() - Date.parse(timestamp)) / 1000);
  if (seconds < 60) return 'just now';
  if (seconds < 3600) return `${Math.floor(seconds / 60)} min ago`;
  if (seconds < 86400) return `${Math.floor(seconds / 3600)} h ago`;
  return `${Math.floor(seconds / 86400)} d ago`;
}

function makeFileUri(folder) {
  return 'file://' + folder.split('/').map(encodeURIComponent).join('/');
}

function reduce(channel, state, action) {
  if (channel === 'ahp-root://') return rootReducer(state, action);
  if (channel.startsWith('ahp-session:')) return sessionReducer(state, action);
  return chatReducer(state, action);
}

// ---- session list -------------------------------------------------------------

function matchesFilter(row, filter) {
  const text = `${row.project?.displayName ?? ''} ${row.title} ${row._meta?.claudeCode?.lastPrompt ?? ''}`;
  return !filter || text.toLowerCase().includes(filter);
}

function makeRowItem(row) {
  const status = describeStatus(row.status);
  const item = make('li');
  item.dataset.session = row.resource;
  item.classList.toggle('selected', row.resource === selected?.session);
  const top = make('div', 'row-top');
  top.append(make('span', `status ${status.className}`, status.label), make('span', 'row-title', row.title));
  const meta = make('div', 'row-meta');
  meta.append(make('span', '', row.project?.displayName || '(no folder)'), make('span', '', describeAge(row.modifiedAt)),
    make('span', '', describeWhere(row)));
  const waitingFor = row._meta?.claudeCode?.waitingFor;
  if (waitingFor) meta.append(make('span', '', `waiting for ${waitingFor}`));
  item.append(top, meta);
  item.addEventListener('click', () => selectSession(row.resource));
  return item;
}

function renderRows() {
  const filter = elements.filter.value.trim().toLowerCase();
  const sorted = [...rows.values()].sort((a, b) => Date.parse(b.modifiedAt) - Date.parse(a.modifiedAt));
  const items = [];

  for (const row of sorted) {
    if (matchesFilter(row, filter)) items.push(makeRowItem(row));
  }

  elements.sessions.replaceChildren(...items);
  elements.connection.textContent = `${rows.size} sessions on this machine · ${hostUrl}`;
}

async function loadAllRows() {
  let cursor;
  do {
    const page = await client.request('listSessions', { channel: 'ahp-root://', limit: listPageSize, ...(cursor ? { cursor } : {}) });
    for (const row of page.items) rows.set(row.resource, row);
    cursor = page.nextCursor;
  } while (cursor !== undefined);
  renderRows();
}

function applyRootNotification(event) {
  if (event.type === 'sessionAdded') rows.set(event.params.summary.resource, event.params.summary);
  else if (event.type === 'sessionRemoved') rows.delete(event.params.session);
  else if (event.type === 'sessionSummaryChanged') {
    const row = rows.get(event.params.session);
    if (row) rows.set(row.resource, { ...row, ...event.params.changes });
  } else return;
  renderRows();
}

// ---- conversation -------------------------------------------------------------

function isReadOnly() {
  return states.get(selected?.chat)?.interactivity === 'read-only';
}

function describeToolCallStatus(toolCall) {
  const words = {
    'streaming': '… preparing', 'pending-confirmation': '! waiting for approval', 'running': '▶ running',
    'pending-result-confirmation': '! result waiting', 'completed': toolCall.success === false ? '✕ failed' : '✓ done',
    'cancelled': `✕ ${toolCall.reason ?? 'cancelled'}`,
  };
  return words[toolCall.status] ?? toolCall.status;
}

function makeConfirmationControls(turnId, toolCall) {
  if (isReadOnly()) return make('div', 'row-meta', 'Answer this in the terminal where the session runs.');

  const answer = approved => client.dispatch(selected.chat, approved
    ? { type: 'chat/toolCallConfirmed', turnId, toolCallId: toolCall.toolCallId, approved: true, confirmed: 'user-action' }
    : { type: 'chat/toolCallConfirmed', turnId, toolCallId: toolCall.toolCallId, approved: false, reason: 'denied' });
  const actions = make('div', 'actions');
  const approve = make('button', '', '✓ Approve');
  const deny = make('button', '', '✕ Deny');
  approve.addEventListener('click', () => answer(true));
  deny.addEventListener('click', () => answer(false));
  actions.append(approve, deny);
  return actions;
}

function renderToolCall(turnId, isActive, toolCall) {
  const box = make('div', 'tool');
  const head = make('div', 'row-top');
  head.append(make('strong', '', toolCall.displayName ?? toolCall.toolName),
    make('span', 'row-title', readText(toolCall.invocationMessage)),
    make('span', 'status', describeToolCallStatus(toolCall)));
  box.append(head);

  if (toolCall.status === 'pending-confirmation' && isActive) box.append(makeConfirmationControls(turnId, toolCall));

  const output = (toolCall.content ?? []).map(item => item.text ?? '').join('\n').trim();
  if (output) box.append(make('pre', '', output));
  return box;
}

function renderPart(turnId, isActive, part) {
  if (part.kind === 'markdown') return make('div', 'markdown', part.content);
  if (part.kind === 'toolCall') return renderToolCall(turnId, isActive, part.toolCall);
  if (part.kind === 'error') return make('div', 'error-part', `✕ ${part.error.message}`);
  if (part.kind === 'reasoning') {
    const details = make('details', 'reasoning');
    details.append(make('summary', '', 'Thinking'), make('pre', '', part.content));
    return details;
  }
  if (part.kind === 'systemNotification') return make('div', 'turn-end', readText(part.content));
  return make('div', 'turn-end', `(${part.kind})`);
}

function renderTurn(turn, isActive) {
  const box = make('div', 'turn');
  box.append(make('div', 'user', turn.message.text));
  for (const part of turn.responseParts) box.append(renderPart(turn.id, isActive, part));
  if (isActive) box.append(make('div', 'turn-end', '▶ working…'));
  else box.append(make('div', 'turn-end', `${turn.state === 'complete' ? '✓' : '✕'} ${turn.state}${turn.duration ? ` · ${(turn.duration / 1000).toFixed(1)} s` : ''}`));
  return box;
}

function renderHeader() {
  const row = rows.get(selected.session);
  const session = states.get(selected.session);
  const chat = states.get(selected.chat);
  const status = describeStatus(chat?.status ?? row?.status);
  const top = make('div', 'row-top');
  top.append(make('span', `status ${status.className}`, status.label),
    make('strong', 'row-title', session?.title ?? row?.title ?? ''));
  if (isReadOnly()) top.append(make('span', 'badge', 'READ-ONLY'));
  const meta = make('div', 'row-meta');
  meta.append(make('span', '', row?.project?.displayName ?? ''), make('span', '', row ? describeWhere(row) : ''),
    make('span', '', selected.session));
  elements.header.replaceChildren(top, meta);
}

function renderConversation() {
  if (!selected) return;
  renderHeader();
  const chat = states.get(selected.chat);
  if (!chat) return;

  const pane = elements.conversation;
  const isNearBottom = pane.scrollHeight - pane.scrollTop - pane.clientHeight < 80;
  const turns = chat.turns.map(turn => renderTurn(turn, false));
  if (chat.activeTurn) turns.push(renderTurn(chat.activeTurn, true));
  pane.replaceChildren(...turns);
  if (isNearBottom) pane.scrollTop = pane.scrollHeight;

  const readOnly = isReadOnly();
  elements.composer.hidden = readOnly;
  elements.notice.hidden = !readOnly;
  elements.notice.textContent = 'Read-only: this session’s claude runs in a terminal or another program. '
    + 'Only that claude can be sent prompts or answer its permission prompts; this window follows it live.';
  elements.send.disabled = chat.activeTurn !== undefined;
  elements.cancel.disabled = chat.activeTurn === undefined;
}

async function subscribeTo(uri) {
  const { result } = await client.subscribe(uri);
  if (result.snapshot) states.set(uri, result.snapshot.state);
}

async function selectSession(sessionUri) {
  if (selected) {
    for (const uri of [selected.session, selected.chat]) {
      client.unsubscribe(uri);
      states.delete(uri);
    }
  }

  const row = rows.get(sessionUri);
  selected = { session: sessionUri, chat: row?.defaultChat ?? sessionUri.replace('ahp-session:', 'ahp-chat:') };
  elements.conversation.replaceChildren(make('div', 'turn-end', 'Loading…'));
  renderRows();

  try {
    await subscribeTo(selected.session);
    await subscribeTo(selected.chat);
  } catch (error) {
    elements.conversation.replaceChildren(make('div', 'error-part', `✕ ${error.message}`));
    return;
  }
  renderConversation();
}

function startTurn(text) {
  client.dispatch(selected.chat, {
    type: 'chat/turnStarted',
    turnId: `desktop-${Date.now()}-${nextTurnNumber++}`,
    startedAt: new Date().toISOString(),
    message: { text, origin: { kind: 'user' } },
  });
}

async function waitForReady(sessionUri) {
  while (states.get(sessionUri)?.lifecycle === 'creating')
    await new Promise(resolve => setTimeout(resolve, 100));
  if (states.get(sessionUri)?.lifecycle === 'failed')
    throw new Error(states.get(sessionUri).creationError?.message ?? 'session failed to start');
}

async function createSession(folder, prompt) {
  if (!folder.startsWith('/')) throw new Error('The folder must be an absolute path');
  const sessionUri = `ahp-session:/${crypto.randomUUID()}`;
  await client.request('createSession', { channel: sessionUri, workingDirectories: [makeFileUri(folder)] });
  await selectSession(sessionUri);
  await waitForReady(sessionUri);
  startTurn(prompt);
}

// ---- events and wiring ---------------------------------------------------------

async function pumpEvents() {
  for await (const { channel, event } of client.events()) {
    if (event.type !== 'action') {
      applyRootNotification(event);
      continue;
    }
    const envelope = event.params;
    if (envelope.rejectionReason !== undefined) {
      elements.notice.hidden = false;
      elements.notice.textContent = `The host refused that: ${envelope.rejectionReason}`;
      continue;
    }
    if (states.has(channel)) states.set(channel, reduce(channel, states.get(channel), envelope.action));
    if (selected && (channel === selected.chat || channel === selected.session)) renderConversation();
  }
  elements.connection.textContent = 'Disconnected from claude-agent-host';
}

function wireControls() {
  elements.filter.addEventListener('input', renderRows);
  elements.composer.addEventListener('submit', event => {
    event.preventDefault();
    const text = elements.prompt.value.trim();
    if (!text || elements.send.disabled) return;
    startTurn(text);
    elements.prompt.value = '';
  });
  elements.prompt.addEventListener('keydown', event => {
    if (event.key === 'Enter' && (event.metaKey || event.ctrlKey)) elements.composer.requestSubmit();
  });
  elements.cancel.addEventListener('click', () => {
    const turn = states.get(selected?.chat)?.activeTurn;
    if (turn) client.dispatch(selected.chat, { type: 'chat/turnCancelled', turnId: turn.id, duration: Date.now() - Date.parse(turn.startedAt) });
  });
  elements['new-session'].addEventListener('click', () => elements['new-session-dialog'].showModal());
  elements['choose-folder'].addEventListener('click', async () => {
    const folder = await window.desktop?.chooseFolder();
    if (folder) elements['new-folder'].value = folder;
  });
  elements['new-session-form'].addEventListener('submit', event => {
    if (event.submitter?.value !== 'create') return;
    createSession(elements['new-folder'].value.trim(), elements['new-prompt'].value.trim())
      .catch(error => { elements.notice.hidden = false; elements.notice.textContent = `✕ ${error.message}`; });
  });
}

async function main() {
  wireControls();
  client = new AhpClient(await WebSocketTransport.connect(hostUrl), { requestTimeoutMs: 0 });
  pumpEvents();
  client.connect();
  const init = await client.initialize({
    clientId: `desktop-${crypto.randomUUID()}`,
    protocolVersions: ['1.0.0'],
    initialSubscriptions: ['ahp-root://'],
  });
  elements['new-folder'].value = decodeURIComponent((init.defaultDirectory ?? '').replace(/^file:\/\//, ''));
  await loadAllRows();
  setInterval(() => loadAllRows().catch(() => {}), listRefreshMs);
}

main().catch(error => {
  elements.connection.textContent = `✕ ${error.message}`;
});
