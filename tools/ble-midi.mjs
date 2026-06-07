export function midiMessageLength(status) {
  const type = status & 0xf0;
  if (type === 0xc0 || type === 0xd0) return 2;
  if (type >= 0x80 && type <= 0xe0) return 3;
  return 0;
}

export function parseBleMidiPacket(bytes) {
  const data = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes);
  const messages = [];
  if (data.length < 2 || (data[0] & 0x80) === 0) return messages;

  let i = 1;
  let runningStatus = 0;
  while (i < data.length) {
    if (data[i] & 0x80) {
      i += 1;
      if (i >= data.length) break;
    }

    let status = data[i];
    if (status & 0x80) {
      runningStatus = status;
      i += 1;
    } else if (runningStatus) {
      status = runningStatus;
    } else {
      i += 1;
      continue;
    }

    const length = midiMessageLength(status);
    if (length === 0 || i + length - 1 > data.length) break;

    const message = [status];
    for (let n = 1; n < length; n += 1) {
      if (data[i] & 0x80) break;
      message.push(data[i]);
      i += 1;
    }
    if (message.length === length) {
      messages.push(message);
    }
  }
  return messages;
}

export function routeBleMidiPacket(bytes) {
  return parseBleMidiPacket(bytes).flatMap((message) => {
    const status = message[0];
    const channel = (status & 0x0f) + 1;
    switch (status & 0xf0) {
      case 0xb0:
        return [{ type: "cc", channel, cc: message[1], value: message[2] }];
      case 0xc0:
        return [{ type: "pc", channel, program: message[1] }];
      default:
        return [];
    }
  });
}
