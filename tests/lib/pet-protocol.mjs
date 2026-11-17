// The few lines of HachimoDock's computer protocol (upstream firmware/protocol.md: one JSON object per line over the USB
// serial port, { topic, payload }) the tests need to play the desktop app HachimiDock.
const enc = new TextEncoder();
const line = (obj) => enc.encode(`${JSON.stringify(obj)}\n`);

/** The two lines the desktop app sends after opening the port (pc/src-tauri/src/usb_serial.rs). The device answers hello. */
export function bindLines({ desktopDeviceId }) {
  return [
    line({ topic: 'bind', payload: { desktopDeviceId } }),
    line({ v: 1, type: 'hello', desktopDeviceId, namespace: 'desk' }),
  ];
}

/** An agent state push: topic state/<agent> (firmware pet_p4_protocol.c handle_state_topic); fields as the desktop app sends them. */
export function agentStateLine({ agent = 'claude-code', state, event = '', title = '', content = '', sessionId = 'test', tsMs = 0 }) {
  return line({
    topic: `state/${agent}`,
    payload: {
      source: agent, state, rawState: state, event, channel: 'clawd-hook', sessionId,
      sessionTitle: title, displayTitle: title, displayContent: content, statusText: state, tsMs,
    },
  });
}

/** Collects the JSON lines a device sends to the computer (hostTx bytes). */
export function createLineReader() {
  const dec = new TextDecoder();
  let rest = '';
  const messages = [];
  return {
    messages,
    push(bytes) {
      rest += dec.decode(bytes, { stream: true });
      let i;
      while ((i = rest.indexOf('\n')) >= 0) {
        const text = rest.slice(0, i).trim();
        rest = rest.slice(i + 1);
        const start = text.indexOf('{');
        if (start < 0) continue;
        try { messages.push(JSON.parse(text.slice(start))); } catch { /* not a protocol line */ }
      }
    },
    /** The device's hello messages (sent every 2 s until bound, and in answer to bind). */
    hellos: () => messages.filter((m) => (m.topic ?? m.type) === 'hello'),
  };
}
