// Drives claude-agent-host through a real Claude session with Microsoft's
// TypeScript AHP client (@microsoft/agent-host-protocol 1.1.0), checking every
// result and action envelope against the published JSON schemas (spec/v1.1.0)
// and every chat against the reference reducers.
//
//   node conformance.mjs <claude-agent-host> <scratch directory>
//
// Costs two short --model haiku turns.

import { spawn } from 'node:child_process';
import { randomUUID } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, rmSync } from 'node:fs';
import { isDeepStrictEqual } from 'node:util';
import { pathToFileURL } from 'node:url';
import path from 'node:path';

import Ajv2020 from 'ajv/dist/2020.js';
import {
  SUPPORTED_PROTOCOL_VERSIONS,
  chatReducer,
  rootReducer,
  sessionReducer,
} from '@microsoft/agent-host-protocol';
import { AhpClient } from '@microsoft/agent-host-protocol/client';
import { WebSocketTransport } from '@microsoft/agent-host-protocol/ws';

const [hostExecutable, scratchDirectory] = process.argv.slice(2);
const turnTimeoutMs = 180_000;
const probeFileName = 'ahp-conformance-probe.txt';
const schemaDirectory = new URL('./schema/', import.meta.url);
const commandsSchemaId = 'https://microsoft.github.io/agent-host-protocol/schema/commands.schema.json';

const findings = [];
function record(ok, what) {
  findings.push({ ok, what });
  console.log(`${ok ? 'PASS' : 'FAIL'}  ${what}`);
}

// ---- schema validation ------------------------------------------------------

const ajv = new Ajv2020({ strict: false, allErrors: true });
ajv.addSchema(JSON.parse(readFileSync(new URL('commands.schema.json', schemaDirectory), 'utf8')));
const validators = new Map();
let validatedCount = 0;
const schemaFailures = [];

// The published schema's EmptyState is {"type":"object","properties":{}}, which
// every object matches, so Snapshot.state's oneOf rejects every non-empty
// state. Each snapshot's state is checked against its own definition instead,
// chosen by the channel's URI scheme, and the rest of the result with it empty.
function stateDefinitionFor(resource) {
  if (resource === 'ahp-root://') return 'RootState';
  if (resource.startsWith('ahp-session:')) return 'SessionState';
  return 'ChatState';
}

function validateSnapshots(definition, value, snapshots) {
  for (const snapshot of snapshots) validate(stateDefinitionFor(snapshot.resource), snapshot.state);
  const emptied = structuredClone(value);
  const emptiedSnapshots = emptied.snapshot ? [emptied.snapshot] : (emptied.snapshots ?? []);
  for (const snapshot of emptiedSnapshots) snapshot.state = {};
  validate(definition, emptied);
}

function validate(definition, value) {
  if (!validators.has(definition))
    validators.set(definition, ajv.getSchema(`${commandsSchemaId}#/$defs/${definition}`));
  const check = validators.get(definition);
  validatedCount += 1;
  if (!check(value))
    schemaFailures.push(`${definition}: ${ajv.errorsText(check.errors)} in ${JSON.stringify(value).slice(0, 400)}`);
}

// ---- host process -------------------------------------------------------------

function startHost() {
  const child = spawn(hostExecutable, ['--port', '0', '--model', 'haiku', '--directory', scratchDirectory], {
    stdio: ['ignore', 'inherit', 'pipe'],
  });
  return new Promise((resolve, reject) => {
    let stderr = '';
    child.stderr.on('data', chunk => {
      stderr += chunk;
      process.stderr.write(chunk);
      const match = /listening on (ws:\/\/[^\s]+)/.exec(stderr);
      if (match) resolve({ child, url: match[1] });
    });
    child.on('exit', code => reject(new Error(`host exited with ${code} before listening`)));
  });
}

function stopHost(host) {
  return new Promise(resolve => {
    host.child.removeAllListeners('exit');
    host.child.on('exit', resolve);
    host.child.kill('SIGTERM');
  });
}

// ---- a client that mirrors state through the reference reducers -------------

class MirroringClient {
  constructor(name) {
    this.name = name;
    this.clientId = `conformance-${name}-${randomUUID()}`;
    this.states = new Map();
    this.lastSeenServerSeq = 0;
    this.subscriptions = new Set();
    this.waiters = [];
    this.rejections = [];
  }

  async connect(url) {
    this.transport = await WebSocketTransport.connect(url);
    this.client = new AhpClient(this.transport, { requestTimeoutMs: turnTimeoutMs });
    this.client.connect();
    this.pumpEvents();
  }

  async pumpEvents() {
    for await (const { event } of this.client.events()) {
      if (event.type !== 'action') continue;
      validate('ActionEnvelope', event.params);
      this.applyEnvelope(event.params);
    }
  }

  applySnapshot(snapshot) {
    this.states.set(snapshot.resource, snapshot.state);
    this.lastSeenServerSeq = Math.max(this.lastSeenServerSeq, snapshot.fromSeq);
  }

  applyEnvelope(envelope) {
    this.lastSeenServerSeq = Math.max(this.lastSeenServerSeq, envelope.serverSeq);
    if (envelope.rejectionReason !== undefined) {
      this.rejections.push(envelope);
    } else {
      const state = this.states.get(envelope.channel);
      if (state !== undefined) this.states.set(envelope.channel, reduce(envelope.channel, state, envelope.action));
    }
    this.notifyWaiters();
  }

  notifyWaiters() {
    this.waiters = this.waiters.filter(waiter => {
      if (!waiter.predicate()) return true;
      waiter.resolve();
      return false;
    });
  }

  waitFor(description, predicate, onEachChange = () => {}) {
    if (predicate()) return Promise.resolve();
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error(`timed out waiting for ${description}`)), turnTimeoutMs);
      this.waiters.push({
        predicate: () => {
          onEachChange();
          return predicate();
        },
        resolve: () => {
          clearTimeout(timer);
          resolve();
        },
      });
    });
  }

  async initialize(initialSubscriptions) {
    const result = await this.client.initialize({
      clientId: this.clientId,
      protocolVersions: SUPPORTED_PROTOCOL_VERSIONS,
      initialSubscriptions,
    });
    validateSnapshots('InitializeResult', result, result.snapshots);
    for (const snapshot of result.snapshots) this.applySnapshot(snapshot);
    for (const uri of initialSubscriptions) this.subscriptions.add(uri);
    return result;
  }

  async subscribe(uri) {
    const { result } = await this.client.subscribe(uri);
    validateSnapshots('SubscribeResult', result, result.snapshot ? [result.snapshot] : []);
    if (result.snapshot) this.applySnapshot(result.snapshot);
    this.subscriptions.add(uri);
    return result.snapshot;
  }

  async reconnect(url) {
    await this.connect(url);
    const result = await this.client.reconnect({
      clientId: this.clientId,
      lastSeenServerSeq: this.lastSeenServerSeq,
      subscriptions: [...this.subscriptions],
    });
    validateSnapshots('ReconnectResult', result, result.snapshots ?? []);
    if (result.type === 'replay') for (const envelope of result.actions) this.applyEnvelope(envelope);
    else for (const snapshot of result.snapshots) this.applySnapshot(snapshot);
    return result;
  }

  async listSessions(params = {}) {
    const result = await this.client.request('listSessions', { channel: 'ahp-root://', ...params });
    validate('ListSessionsResult', result);
    return result;
  }

  async shutdown() {
    const closeTimeoutMs = 5000;
    await Promise.race([this.client.shutdown(), new Promise(resolve => setTimeout(resolve, closeTimeoutMs))]);
  }
}

function reduce(channel, state, action) {
  if (channel === 'ahp-root://') return rootReducer(state, action);
  if (channel.startsWith('ahp-session:')) return sessionReducer(state, action);
  return chatReducer(state, action);
}

// ---- reading chat state --------------------------------------------------------

function allParts(chat) {
  const parts = chat.turns.flatMap(turn => turn.responseParts);
  return chat.activeTurn ? parts.concat(chat.activeTurn.responseParts) : parts;
}

function findToolCalls(chat) {
  return allParts(chat).filter(part => part.kind === 'toolCall').map(part => part.toolCall);
}

function readMarkdown(turn) {
  return turn.responseParts.filter(part => part.kind === 'markdown').map(part => part.content).join('');
}

function withoutUndefined(value) {
  return JSON.parse(JSON.stringify(value));
}

// ---- the run --------------------------------------------------------------------

async function runFirstTurn(url) {
  const client = new MirroringClient('a');
  await client.connect(url);
  const init = await client.initialize(['ahp-root://']);
  record(init.protocolVersion === '1.0.0', `initialize negotiated ${init.protocolVersion} from [${SUPPORTED_PROTOCOL_VERSIONS}]`);
  record(client.states.get('ahp-root://')?.agents?.[0]?.provider === 'claude-code', 'root snapshot lists the claude-code agent');

  const sessionId = randomUUID();
  const sessionUri = `ahp-session:/${sessionId}`;
  await client.client.request('createSession', {
    channel: sessionUri,
    provider: 'claude-code',
    workingDirectories: [pathToFileURL(scratchDirectory).href],
  });
  await client.subscribe(sessionUri);
  await client.waitFor('session/ready', () => client.states.get(sessionUri)?.lifecycle === 'ready');
  record(true, 'createSession, subscribe and session/ready');

  const chatUri = client.states.get(sessionUri).defaultChat;
  await client.subscribe(chatUri);

  let deltaCount = 0;
  const countDeltas = () => {
    deltaCount = allParts(client.states.get(chatUri)).filter(part => part.kind === 'markdown').reduce((n, p) => n + p.content.length, 0);
  };

  client.client.dispatch(chatUri, {
    type: 'chat/turnStarted',
    turnId: 'turn-1',
    startedAt: new Date().toISOString(),
    message: {
      text: `Use the Bash tool to run exactly this command and nothing else: touch ${probeFileName} . Then reply with the single word done.`,
      origin: { kind: 'user' },
      model: { id: 'haiku' },
    },
  });

  await client.waitFor('a tool call waiting for confirmation, listed in session.inputNeeded', () =>
    findToolCalls(client.states.get(chatUri)).some(call => call.status === 'pending-confirmation')
    && (client.states.get(sessionUri).inputNeeded?.length ?? 0) > 0);
  const pending = findToolCalls(client.states.get(chatUri)).find(call => call.status === 'pending-confirmation');
  const session = client.states.get(sessionUri);
  record((client.states.get(chatUri).status & 24) === 24, 'chat status carries InputNeeded while the permission prompt is open');
  record(session.inputNeeded?.some(entry => entry.kind === 'toolConfirmation' && entry.toolCall.toolCallId === pending.toolCallId) === true,
    'session.inputNeeded lists the tool confirmation');
  console.log(`      pending tool call: ${pending.toolName} — ${JSON.stringify(pending.invocationMessage)}`);

  client.client.dispatch(chatUri, {
    type: 'chat/toolCallConfirmed',
    turnId: 'turn-1',
    toolCallId: pending.toolCallId,
    approved: true,
    confirmed: 'user-action',
  });

  await client.waitFor('the turn to finish', () => client.states.get(chatUri).turns.length === 1, countDeltas);
  const chat = client.states.get(chatUri);
  const turn = chat.turns[0];
  const approved = turn.responseParts.find(part => part.kind === 'toolCall' && part.toolCall.toolCallId === pending.toolCallId);
  record(turn.state === 'complete', `turn ended ${turn.state}`);
  record(approved?.toolCall.status === 'completed' && approved.toolCall.success === true, 'approved tool call completed successfully');
  record(existsSync(path.join(scratchDirectory, probeFileName)), `claude ran the approved command (${probeFileName} exists)`);
  record(/done/i.test(readMarkdown(turn)), `streamed answer: ${JSON.stringify(readMarkdown(turn).slice(0, 80))}`);
  record(client.states.get(sessionUri).inputNeeded === undefined, 'session.inputNeeded is empty again');

  // The core check: state built by Microsoft's reducers from our envelopes
  // equals the snapshot the host itself serves.
  const fresh = new MirroringClient('b');
  await fresh.connect(url);
  await fresh.initialize([]);
  const snapshot = await fresh.subscribe(chatUri);
  record(isDeepStrictEqual(withoutUndefined(chat), snapshot.state), 'reference chatReducer over the action stream equals the host snapshot');
  const sessionSnapshot = await fresh.subscribe(sessionUri);
  record(isDeepStrictEqual(withoutUndefined(client.states.get(sessionUri)), sessionSnapshot.state),
    'reference sessionReducer over the action stream equals the host snapshot');

  // Disconnect A, change state through B, reconnect A on a new socket.
  console.log('      disconnecting A');
  await client.shutdown();
  console.log('      renaming the session through B');
  fresh.client.dispatch(sessionUri, { type: 'session/titleChanged', title: 'Renamed while A was away' });
  await fresh.waitFor('the rename', () => fresh.states.get(sessionUri).title === 'Renamed while A was away');
  console.log('      reconnecting A');
  const reconnect = await client.reconnect(url);
  record(reconnect.type === 'replay' && reconnect.actions.length > 0, `reconnect answered ${reconnect.type} with ${reconnect.actions?.length ?? 0} missed envelope(s)`);
  record(client.states.get(sessionUri).title === 'Renamed while A was away', 'replayed rename applied by the reference reducer');
  const afterRename = await fresh.subscribe(sessionUri);
  record(isDeepStrictEqual(withoutUndefined(client.states.get(sessionUri)), afterRename.state), 'after reconnect, A\'s session state equals the host snapshot');

  const unsupported = await new Promise(resolve => {
    const before = client.rejections.length;
    client.client.dispatch(chatUri, { type: 'chat/draftChanged', draft: { text: 'x', origin: { kind: 'user' } } });
    client.waitFor('a rejection', () => client.rejections.length > before).then(() => resolve(client.rejections.at(-1)));
  });
  record(typeof unsupported.rejectionReason === 'string', `unsupported action echoed with rejectionReason: ${unsupported.rejectionReason}`);

  const listing = await fresh.listSessions({ limit: 5 });
  record(listing.items.some(item => item.resource === sessionUri), `listSessions (limit 5) includes the new session; nextCursor ${listing.nextCursor !== undefined ? 'present' : 'absent'}`);

  await client.shutdown();
  await fresh.shutdown();
  return { sessionUri, chatUri };
}

async function runResumedTurn(url, { sessionUri, chatUri }) {
  const client = new MirroringClient('c');
  await client.connect(url);
  await client.initialize(['ahp-root://']);

  const everything = [];
  let page = await client.listSessions({ limit: 100 });
  everything.push(...page.items);
  while (page.nextCursor !== undefined) {
    page = await client.listSessions({ limit: 100, cursor: page.nextCursor });
    everything.push(...page.items);
  }
  const ours = everything.find(item => item.resource === sessionUri);
  const terminals = everything.filter(item => item._meta?.claudeCode?.runningIn === 'terminal');
  record(ours !== undefined, `a new host lists the session from its transcript (${everything.length} sessions on this machine)`);
  console.log(`      ${terminals.length} listed as running in a terminal, e.g. ${terminals.slice(0, 3).map(t => `${t.project?.displayName}: ${t.title} [status ${t.status}]`).join('; ')}`);

  const snapshot = await client.subscribe(chatUri);
  record(snapshot.state.turns.length === 1 && snapshot.state.turns[0].message.text.includes(probeFileName),
    'subscribing loads the earlier turn from the transcript');

  client.client.dispatch(chatUri, {
    type: 'chat/turnStarted',
    turnId: 'turn-2',
    startedAt: new Date().toISOString(),
    message: { text: 'What file did you just create? Reply with only its name.', origin: { kind: 'user' } },
  });
  await client.waitFor('the resumed turn to finish', () => client.states.get(chatUri).turns.length === 2);
  const answer = readMarkdown(client.states.get(chatUri).turns[1]);
  record(answer.includes(probeFileName), `resumed claude remembers the first turn: ${JSON.stringify(answer.slice(0, 80))}`);

  const fresh = await client.subscribe(chatUri);
  record(isDeepStrictEqual(withoutUndefined(client.states.get(chatUri)), fresh.state), 'reference chatReducer equals the snapshot after the resumed turn');

  await client.client.request('disposeSession', { channel: sessionUri });
  record(true, 'disposeSession');
  await client.shutdown();
}

async function main() {
  rmSync(scratchDirectory, { recursive: true, force: true });
  mkdirSync(scratchDirectory, { recursive: true });

  let host = await startHost();
  const created = await runFirstTurn(host.url);
  await stopHost(host);

  host = await startHost();
  await runResumedTurn(host.url, created);
  await stopHost(host);

  record(schemaFailures.length === 0, `${validatedCount} results, states and envelopes validated against the spec/v1.1.0 JSON schemas`);
  for (const failure of schemaFailures.slice(0, 10)) console.log(`      ${failure}`);

  const failed = findings.filter(finding => !finding.ok).length;
  console.log(`\n${findings.length - failed} passed, ${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}

main().catch(error => {
  console.error(error);
  process.exit(1);
});
