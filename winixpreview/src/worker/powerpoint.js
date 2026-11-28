// SPDX-License-Identifier: GPL-3.0-or-later
const assets = new Map();
const maxMediaBytes = 24 * 1024 * 1024;
const maxSvgBytes = 16 * 1024 * 1024;
const assetPrefix = 'winixpreview-asset:';
const emptyImage = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAACklEQVR4nGNgAAIAAAUAAelVyMoAAAAASUVORK5CYII=';
let nextAsset = 0;
let input;
let legacyDeck;
let core;

function bytes(data) {
    return ArrayBuffer.isView(data)
        ? new Uint8Array(data.buffer, data.byteOffset, data.byteLength)
        : new Uint8Array(data);
}

globalThis.TextDecoder = class {
    constructor(encoding = 'utf-8', options = {}) {
        this.encoding = String(encoding).trim().toLowerCase();
        this.fatal = !!options.fatal;
    }
    decode(data = new Uint8Array(), options = {}) {
        // fflate uses its own streaming decoder when the host lacks one.
        if (options.stream) throw new TypeError('Streaming text decoding is unavailable');
        return decodePowerPointText(bytes(data), this.encoding, this.fatal);
    }
};
globalThis.TextEncoder = class {
    encode(text = '') {
        return encodePowerPointText(String(text));
    }
};
globalThis.Blob = class {
    constructor(parts = [], options = {}) {
        this.parts = parts.map(part => typeof part === 'string' ? new TextEncoder().encode(part) : bytes(part));
        this.type = options.type ?? '';
        this.size = this.parts.reduce((total, part) => total + part.byteLength, 0);
    }
    async arrayBuffer() {
        if (this.parts.length === 1) {
            const part = this.parts[0];
            if (part.byteOffset === 0 && part.byteLength === part.buffer.byteLength) return part.buffer;
        }
        const joined = new Uint8Array(this.size);
        let offset = 0;
        for (const part of this.parts) {
            joined.set(part, offset);
            offset += part.byteLength;
        }
        return joined.buffer;
    }
};
globalThis.URL = class {
    constructor(href) {
        this.href = String(href);
        const scheme = /^([a-z][a-z0-9+.-]*:)/i.exec(this.href);
        if (!scheme) throw new TypeError('Invalid absolute URL');
        this.protocol = scheme[1].toLowerCase();
    }
    static createObjectURL(blob) {
        const id = assetPrefix + ++nextAsset;
        assets.set(id, blob);
        return id;
    }
    static revokeObjectURL(id) {
        assets.delete(id);
    }
};
globalThis.atob = value => {
    const data = Uint8Array.fromBase64(String(value));
    let result = '';
    for (let offset = 0; offset < data.length; offset += 4096) {
        result += String.fromCharCode(...data.subarray(offset, offset + 4096));
    }
    return result;
};
globalThis.btoa = value => {
    const data = new Uint8Array(value.length);
    for (let i = 0; i < value.length; ++i) {
        const byte = value.charCodeAt(i);
        if (byte > 255) throw new TypeError('Invalid binary string');
        data[i] = byte;
    }
    return data.toBase64();
};

const parseOptions = {
    lazy: true,
    embeddedFonts: 'source',
    zip: {
        maxEntries: 16000,
        maxEntryBytes: 160 * 1024 * 1024,
        maxTotalBytes: 640 * 1024 * 1024,
        maxCompressionRatio: 3000
    }
};

function dropDeck(deck) {
    deck?.dispose?.();
    assets.clear();
}

globalThis.openPowerPoint = async (buffer, legacy) => {
    input = new Uint8Array(buffer);
    let deck;
    try {
        core ??= await import('@web-ppt/core');
        deck = await core.parse(input, parseOptions);
        if (legacy) legacyDeck = deck;
        return {count: deck.slides.length, width: deck.width, height: deck.height};
    } finally {
        if (!legacyDeck) dropDeck(deck);
    }
};

function correctRtlAnchor(tag) {
    if (!tag.includes('direction="rtl"')) return tag;
    return tag.replace(/text-anchor="(start|end)"/, (_, anchor) =>
        'text-anchor="' + (anchor === 'start' ? 'end' : 'start') + '"');
}

async function imageFor(source) {
    if (source.startsWith(assetPrefix)) {
        const blob = assets.get(source);
        if (!blob || blob.size > maxMediaBytes) return emptyImage;
        const data = blob.parts.length === 1 ? blob.parts[0] : bytes(await blob.arrayBuffer());
        return preparePowerPointImage(data, blob.type) ?? emptyImage;
    }
    const match = /^data:(image\/[\w.+-]+);base64,([A-Za-z0-9+/=]+)$/.exec(source);
    if (!match || match[2].length > maxMediaBytes * 4 / 3) return emptyImage;
    return preparePowerPointImage(Uint8Array.fromBase64(match[2]), match[1]) ?? emptyImage;
}

globalThis.renderPowerPoint = async index => {
    let deck = legacyDeck;
    try {
        // PPTX slides and their resources are lazy. Give each render a fresh
        // package view so its decoded parts do not accumulate across scrolling.
        deck ??= await core.parse(input, parseOptions);
        const slide = deck.slides[index];
        if (!slide) throw new RangeError('Invalid PowerPoint slide');
        const svg = core.renderSlideToSvg(deck, slide, {textMode: 'svg'})
            .replace(/<text\b[^>]*>/g, correctRtlAnchor)
            .replace(/<style\b[^>]*>[\s\S]*?<\/style>/gi, '')
            .replace(/(<a\b[^>]*?\s(?:xlink:)?href=")[^"]*"/g, '$1"');
        if (svg.length > maxSvgBytes) throw new RangeError('PowerPoint slide exceeds its SVG budget');
        const images = /(<image\b[^>]*?\s(?:xlink:)?href=")([^"]*)"/g;
        const prepared = new Map();
        let end = 0;
        let total = 0;
        const parts = [];
        for (const match of svg.matchAll(images)) {
            const [, attribute, source] = match;
            let uri = prepared.get(source);
            if (uri === undefined) {
                uri = await imageFor(source);
                prepared.set(source, uri);
            }
            total += match.index - end + attribute.length + uri.length + 1;
            if (total > maxSvgBytes) throw new RangeError('PowerPoint slide exceeds its image budget');
            parts.push(svg.slice(end, match.index), attribute, uri, '"');
            end = match.index + match[0].length;
        }
        if (total + svg.length - end > maxSvgBytes) throw new RangeError('PowerPoint slide exceeds its SVG budget');
        parts.push(svg.slice(end));
        return parts.join('');
    } finally {
        if (!legacyDeck) dropDeck(deck);
    }
};
