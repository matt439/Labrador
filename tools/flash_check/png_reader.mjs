import { readFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';

// Reads the PNGs LineSweeperCapture writes and any other 8-bit truecolour,
// non-interlaced one, with or without alpha. Returns RGB bytes; alpha is not
// what a screen shows and is dropped.
export function readPng(file) {
	const data = readFileSync(file);
	const signature = [137, 80, 78, 71, 13, 10, 26, 10];
	if (data.length < 8 || signature.some((byte, index) => data[index] !== byte)) {
		throw new Error(`${file} is not a PNG.`);
	}
	let width = 0;
	let height = 0;
	let channels = 0;
	const compressed = [];
	for (let offset = 8; offset < data.length;) {
		if (offset + 12 > data.length) {
			throw new Error(`${file} has a truncated PNG chunk header.`);
		}
		const length = data.readUInt32BE(offset);
		if (offset + 12 + length > data.length) {
			throw new Error(`${file} has a truncated PNG chunk body.`);
		}
		const type = data.toString('latin1', offset + 4, offset + 8);
		const body = data.subarray(offset + 8, offset + 8 + length);
		if (type === 'IHDR') {
			if (length !== 13) {
				throw new Error(`${file} has an invalid IHDR chunk length (${length}).`);
			}
			width = body.readUInt32BE(0);
			height = body.readUInt32BE(4);
			const depth = body[8];
			const colour = body[9];
			if (depth !== 8 || (colour !== 2 && colour !== 6) || body[12] !== 0) {
				throw new Error(`${file} is not 8-bit RGB or RGBA without interlacing.`);
			}
			channels = colour === 2 ? 3 : 4;
		} else if (type === 'IDAT') {
			compressed.push(body);
		} else if (type === 'IEND') {
			break;
		}
		offset += 12 + length;
	}
	if (width === 0 || height === 0) {
		throw new Error(`${file} has no IHDR image header, or an empty image.`);
	}
	const raw = inflateSync(Buffer.concat(compressed));
	const stride = width * channels;
	if (raw.length !== height * (stride + 1)) {
		throw new Error(`${file} holds ${raw.length} bytes of image data where a ${width}x${height} image ` +
			`holds ${height * (stride + 1)}.`);
	}
	const rows = new Uint8Array(stride * height);
	for (let y = 0; y < height; ++y) {
		const filter = raw[y * (stride + 1)];
		const source = y * (stride + 1) + 1;
		const row = y * stride;
		const above = row - stride;
		for (let x = 0; x < stride; ++x) {
			const a = x >= channels ? rows[row + x - channels] : 0;
			const b = y > 0 ? rows[above + x] : 0;
			const c = x >= channels && y > 0 ? rows[above + x - channels] : 0;
			let predictor = 0;
			if (filter === 1) {
				predictor = a;
			} else if (filter === 2) {
				predictor = b;
			} else if (filter === 3) {
				predictor = (a + b) >> 1;
			} else if (filter === 4) {
				const p = a + b - c;
				const pa = Math.abs(p - a);
				const pb = Math.abs(p - b);
				const pc = Math.abs(p - c);
				predictor = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
			} else if (filter !== 0) {
				throw new Error(`${file} has an unknown PNG filter ${filter}.`);
			}
			rows[row + x] = (raw[source + x] + predictor) & 0xff;
		}
	}
	if (channels === 3) {
		return { width, height, rgb: rows };
	}
	const rgb = new Uint8Array(width * height * 3);
	for (let i = 0, j = 0; i < rows.length; i += 4, j += 3) {
		rgb[j] = rows[i];
		rgb[j + 1] = rows[i + 1];
		rgb[j + 2] = rows[i + 2];
	}
	return { width, height, rgb };
}
