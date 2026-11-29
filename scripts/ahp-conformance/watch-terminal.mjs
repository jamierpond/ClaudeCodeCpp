// Starts Claude Code's terminal UI in a private tmux session, then watches it
// through claude-agent-host with Microsoft's TypeScript AHP client: the
// listing shows it running in a terminal, the chat follows its transcript, a
// permission prompt shows as a tool call waiting for confirmation, the host
// refuses to answer it, and the turn ends once the terminal answers it.
//
//   node watch-terminal.mjs <claude-agent-host> <scratch directory>
//
// Keys go only to the tmux session this script creates. Costs one haiku turn.

import { execFileSync, spawn } from 'node:child_process';
import { randomUUID } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync } from 'node:fs';
import { homedir } from 'node:os';
import path from 'node:path';
import { isDeepStrictEqual } from 'node:util';

import { chatReducer } from '@microsoft/agent-host-protocol';
import { AhpClient } from '@microsoft/agent-host-protocol/client';
import { WebSocketTransport } from '@microsoft/agent-host-protocol/ws';

const [hostExecutable, scratchDirectory] = process.argv.slice(2);
const tmuxSession = `ahp-watch-${randomUUID().slice(0, 8)}`;
const probeFileName = 'watch-probe.txt';
const waitTimeoutMs = 120_000;
const pollIntervalMs = 500;
const registryDirectory = path.join(process.env.CLAUDE_CONFIG_DIR ?? path.join(homedir(), '.claude'), 'sessions');

const findings = [];
function record(ok, what) {
  findings.push(ok);
  console.log(`${ok ? 'PASS' : 'FAIL'}  ${what}`);
}

const sleep = milliseconds => new Promise(resolve => setTimeout(resolve, milliseconds));

async function waitUntil(description, read) {
  const deadline = Date.now() + waitTimeoutMs;
  while (Date.now() < deadline) {
    const value = read();
    if (value) return value;
    await sleep(pollIntervalMs);
  }
  throw new Error(`timed out waiting for ${description}`);
}

function tmux(...args) {
  return execFileSync('tmux', args, { encoding: 'utf8' });
}

function findRegistryEntry() {
  for (const name of readdirSync(registryDirectory).filter(file => file.endsWith('.json'))) {
    try {
      const entry = JSON.parse(readFileSync(path.join(registryDirectory, name), 'utf8'));
      if (entry.tmux?.startsWith(`${tmuxSession}:`)) return entry;
    } catch {
      // A registry file being rewritten; the next poll reads it whole.
    }
  }
  return undefined;
}

function startHost() {
  const child = spawn(hostExecutable, ['--port', '0'], { stdio: ['ignore', 'inherit', 'pipe'] });
  return new Promise((resolve, reject) => {
    let stderr = '';
    child.stderr.on('data', chunk => {
      stderr += chunk;
      const match = /listening on (ws:\/\/[^\s]+)/.exec(stderr);
      if (match) resolve({ child, url: match[1] });
    });
    child.on('exit', code => reject(new Error(`host exited with ${code}`)));
  });
}

function findToolCalls(chat) {
  const parts = chat.turns.flatMap(turn => turn.responseParts).concat(chat.activeTurn?.responseParts ?? []);
  return parts.filter(part => part.kind === 'toolCall').map(part => part.toolCall);
}

async function main() {
  rmSync(scratchDirectory, { recursive: true, force: true });
  mkdirSync(scratchDirectory, { recursive: true });
  tmux('new-session', '-d', '-s', tmuxSession, '-x', '160', '-y', '50', '-c', scratchDirectory,
    'env -u CLAUDECODE -u CLAUDE_CODE_ENTRYPOINT claude --model haiku --permission-mode manual');
  let host;
  let client;

  try {
    const entry = await waitUntil('the terminal claude to register', findRegistryEntry);
    const chatUri = `ahp-chat:/${entry.sessionId}`;
    const sessionUri = `ahp-session:/${entry.sessionId}`;
    // Let the terminal UI finish drawing before typing into it.
    await sleep(3000);
    tmux('send-keys', '-t', tmuxSession, '-l', `Run this exact bash command: touch ${probeFileName}`);
    await sleep(500);
    tmux('send-keys', '-t', tmuxSession, 'Enter');
    await waitUntil('the transcript to exist', () =>
      existsSync(path.join(homedir(), '.claude', 'projects')) && findRegistryEntry()?.status !== 'idle');

    host = await startHost();
    client = new AhpClient(await WebSocketTransport.connect(host.url));
    client.connect();
    await client.initialize({ clientId: 'watch-check', protocolVersions: ['1.0.0'] });

    const listing = await client.request('listSessions', { channel: 'ahp-root://', limit: 50 });
    const row = listing.items.find(item => item.resource === sessionUri);
    record(row?._meta?.claudeCode?.runningIn === 'terminal', `the terminal session is listed as running in a terminal (tmux pane ${row?._meta?.claudeCode?.tmuxPane})`);

    let chat;
    const rejections = [];
    (async () => {
      for await (const { event } of client.events()) {
        if (event.type !== 'action') continue;
        if (event.params.rejectionReason !== undefined) rejections.push(event.params.rejectionReason);
        else if (event.params.channel === chatUri && chat) chat = chatReducer(chat, event.params.action);
      }
    })();
    const { result } = await client.subscribe(chatUri);
    chat = result.snapshot.state;
    record(chat.interactivity === 'read-only', `the chat is read-only (interactivity ${chat.interactivity})`);

    const pending = await waitUntil('the permission prompt to show as a pending tool call', () =>
      findToolCalls(chat).find(call => call.status === 'pending-confirmation'));
    record((chat.status & 24) === 24, `permission prompt seen: ${JSON.stringify(pending.invocationMessage)}, chat status ${chat.status}`);

    client.dispatch(chatUri, { type: 'chat/toolCallConfirmed', turnId: chat.activeTurn.id, toolCallId: pending.toolCallId, approved: true, confirmed: 'user-action' });
    await waitUntil('the host to refuse the answer', () => rejections.length > 0);
    record(true, `the host refuses to answer it: ${rejections[0]}`);

    tmux('send-keys', '-t', tmuxSession, 'Enter');
    await waitUntil('the turn to end', () => chat.turns.length > 0 && !chat.activeTurn);
    const call = findToolCalls(chat).find(toolCall => toolCall.toolCallId === pending.toolCallId);
    record(call?.status === 'completed' && existsSync(path.join(scratchDirectory, probeFileName)),
      `answered in the terminal: tool call ${call?.status}, ${probeFileName} ${existsSync(path.join(scratchDirectory, probeFileName)) ? 'exists' : 'missing'}`);

    const fresh = await client.request('subscribe', { channel: chatUri });
    record(isDeepStrictEqual(JSON.parse(JSON.stringify(chat)), fresh.snapshot.state), 'the followed chat equals the host snapshot');
  } finally {
    tmux('kill-session', '-t', tmuxSession);
    if (client) await Promise.race([client.shutdown(), sleep(3000)]);
    if (host) host.child.kill('SIGTERM');
  }

  const failed = findings.filter(ok => !ok).length;
  console.log(`\n${findings.length - failed} passed, ${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}

main().catch(error => {
  console.error(error);
  try { tmux('kill-session', '-t', tmuxSession); } catch { /* already gone */ }
  process.exit(1);
});
