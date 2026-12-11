// Teboview / Tebo-ICT (.tvw) boardview reader.
//
// Structure and field layout follow eagleview's TeboBoard.cpp:
//   MIT License, Copyright (c) 2019-2020 Pavel Kovalenko
// Only nets, parts, pins and pads are kept; traces, drills, probes and fixtures are skipped.
// Coordinates in the file are hundredths of a mil.

#include "TVWFile.h"

#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace {

struct Reader {
	const uint8_t *b;
	size_t n, p = 0;
	Reader(const std::vector<char> &buf) : b((const uint8_t *)buf.data()), n(buf.size()) {}

	void need(size_t k) {
		if (p + k > n || p + k < p) throw std::runtime_error("unexpected end of file");
	}
	void skip(size_t k) {
		need(k);
		p += k;
	}
	uint8_t u8() {
		need(1);
		return b[p++];
	}
	bool b8() {
		uint8_t v = u8();
		if (v > 1) fail("bad boolean");
		return v != 0;
	}
	uint32_t u32() {
		need(4);
		uint32_t v = (uint32_t)b[p] | ((uint32_t)b[p + 1] << 8) | ((uint32_t)b[p + 2] << 16) | ((uint32_t)b[p + 3] << 24);
		p += 4;
		return v;
	}
	int32_t s32() {
		return (int32_t)u32();
	}
	std::string str() {
		uint8_t len = u8();
		need(len);
		std::string s((const char *)b + p, len);
		p += len;
		return s;
	}
	void fail(const char *what) {
		char msg[128];
		snprintf(msg, sizeof(msg), "TVW: %s at offset 0x%zx", what, p);
		throw std::runtime_error(msg);
	}
	void expect(bool c, const char *what) {
		if (!c) fail(what);
	}
	// sanity limit for counts read from the file
	uint32_t count(uint32_t c, size_t minItemSize) {
		if (minItemSize && c > (n - p) / minItemSize + 1) fail("count too large");
		return c;
	}
};

// Position-dependent substitution used for the header strings.
std::string DecodeString(std::string s) {
	for (size_t i = 0; i < s.size(); i++) {
		int c = (unsigned char)s[i];
		if ('a' <= c && c <= 'j') {
			int x = c - (int)(i % 3) - 4;
			if (x < 'a') x += 10;
			s[i] = (char)(154 - x);
		} else if ('k' <= c && c <= 'z') {
			int x = c - (int)(i % 10) - 5;
			if (x < 'k') x += 16;
			s[i] = (char)x;
		} else if ('A' <= c && c <= 'Z') {
			int x = c + (int)(i % 10) + 5;
			if (x > 'Z') x -= 26;
			s[i] = (char)x;
		} else if ('0' <= c && c <= '9') {
			int x = c + (int)(i % 3) + 4;
			if (x > '9') x -= 10;
			s[i] = (char)(x + 49);
		}
	}
	return s;
}

struct Pad {
	int32_t net;
	int32_t x, y;
	bool hole;
};

struct Layer {
	uint32_t kind  = 0; // 3 logic, 1 through
	uint32_t ltype = 0; // 1 top, 2 bottom, ...
	std::vector<Pad> pads;
};

void SkipShape(Reader &r) {
	r.expect(r.u32() == 1, "shape header");
	r.skip(8); // size
	uint32_t type = r.u32();
	switch (type) {
		case 0: r.skip(8); break;     // round
		case 1:                       // rect: turn, extra
		case 3: r.skip(8); break;     // round rect: turn, corner radius
		case 5: {                     // polygon
			r.u32();
			r.str();
			r.skip(16); // bbox
			uint32_t sub = r.count(r.u32(), 4);
			for (uint32_t i = 0; i < sub; i++) {
				uint32_t st = r.u32();
				if (st == 2) {
					r.skip(12);
					uint32_t vc = r.count(r.u32(), 8);
					r.skip((size_t)vc * 8);
				} else if (st == 5) {
					r.skip(12 + 16 + 4);
				} else
					r.fail("unknown polygon element");
			}
			break;
		}
		default: r.fail("unknown pad shape");
	}
}

void ReadPads(Reader &r, Layer &L, uint32_t shapeCount) {
	uint32_t n = r.count(r.u32(), 15);
	if (!n) return;
	r.expect(r.u32() == 2, "pad list header");
	L.pads.reserve(n);
	for (uint32_t i = 0; i < n; i++) {
		Pad pad;
		pad.net        = r.s32();
		uint32_t dcode = r.u32();
		pad.x          = r.s32();
		pad.y          = r.s32();
		bool exposed   = r.b8();
		bool copper    = r.b8();
		uint8_t tp     = r.u8();
		r.expect(dcode >= 10 && dcode - 10 < shapeCount, "pad shape index");
		pad.hole = false;
		if (copper) {
			bool something = r.b8();
			if (tp == 1) r.skip(12);
			if (exposed || something) r.skip(16);
			pad.hole = r.b8();
			r.u8();
			if (pad.hole) r.skip(7 + 8 + 1);
		}
		L.pads.push_back(pad);
	}
}

void SkipLines(Reader &r) {
	uint32_t n = r.count(r.u32(), 24);
	if (!n) return;
	r.expect(r.u32() == 0, "line list header");
	r.skip((size_t)n * 24);
}

void SkipArcs(Reader &r) {
	uint32_t n = r.count(r.u32(), 28);
	if (!n) return;
	r.expect(r.u32() == 0, "arc list header");
	r.skip((size_t)n * 28);
}

void SkipSurfaces(Reader &r) {
	uint32_t n = r.count(r.u32(), 16);
	if (!n) return;
	r.expect(r.u32() == 2, "surface list header");
	for (uint32_t i = 0; i < n; i++) {
		r.s32();
		uint32_t ec = r.count(r.u32(), 8);
		r.skip((size_t)ec * 8);
		r.s32();
		uint32_t voids = r.count(r.u32(), 8);
		if (voids) {
			for (uint32_t v = 0; v < voids; v++) {
				r.expect(r.u32() <= 1, "cutout tag");
				uint32_t c = r.count(r.u32(), 8);
				r.skip((size_t)c * 8);
			}
			r.u32();
		}
	}
}

void SkipUnknownItems(Reader &r) {
	uint32_t n = r.count(r.u32(), 36);
	r.u32();
	if (n) {
		for (uint32_t i = 0; i < n; i++) {
			r.str();
			r.skip(8 + 24 + 3 + 4);
		}
		r.expect(r.u32() == 0, "unknown items tail");
	}
	r.expect(r.u32() == 7, "unknown items end marker");
}

void SkipTestpoints(Reader &r) {
	uint32_t n = r.count(r.u32(), 42);
	r.skip((size_t)n * 42);
	r.expect(r.u32() == 0, "test point block");
	r.expect(r.u32() == 4, "test point block");
	for (int k = 0; k < 2; k++) {
		uint32_t c = r.count(r.u32(), 54);
		r.u32();
		r.skip((size_t)c * 54);
	}
	uint32_t c   = r.count(r.u32(), 9);
	uint32_t prm = r.u32();
	r.skip((size_t)c * 9);
	if (prm == 1) r.skip(12);
}

Layer ReadObject(Reader &r) {
	Layer L;
	for (int k = 0; k < 4 && !L.kind; k++) L.kind = r.u32();
	uint32_t m0 = r.u32(), m1 = r.u32();
	r.expect(m0 == 2 && m1 == 1, "layer header");
	r.str();
	r.str();
	r.str();
	L.ltype = r.u32();
	r.skip(8); // colours
	if (L.kind == 3) {
		uint32_t shapes = r.u32();
		if (shapes) {
			r.expect(shapes >= 10, "shape count");
			shapes -= 10;
			for (uint32_t i = 0; i < shapes; i++) SkipShape(r);
		}
		if (shapes) {
			uint32_t order = r.u32();
			r.expect(order == 1 || order == 2, "layer data order");
			r.expect(r.u32() == 0, "layer data flags");
			r.expect(r.u32() == 1, "layer data flags");
			ReadPads(r, L, shapes);
			SkipLines(r);
			SkipArcs(r);
			SkipSurfaces(r);
			if (order == 2) {
				r.skip(16);
				SkipLines(r);
				SkipArcs(r);
				r.expect(r.u32() == 0, "extra data tail");
			}
		}
		SkipUnknownItems(r);
		SkipTestpoints(r);
	} else if (L.kind == 1) {
		r.expect(r.u32() == 0 && r.u32() == 0, "drill layer header");
		uint32_t tools = r.u32();
		if (tools == 0) return L; // empty drill layer: the next object follows (after zero padding)
		r.skip((size_t)(tools - 1) * 29);
		r.expect(r.u8() == 0, "drill layer");
		uint32_t drills = r.count(r.u32(), 17);
		r.u32();
		r.skip(16);
		for (uint32_t i = 0; i < drills; i++) {
			uint8_t code = r.u8();
			if (code == 0x08)
				r.skip(16);
			else if (code == 0x0A || code == 0x0B)
				r.skip(28);
			else
				r.fail("unknown drill record");
		}
	} else
		r.fail("unknown layer kind");
	return L;
}

void SkipFixtureData(Reader &r) {
	r.skip(4 + 24 + 3);
	uint32_t items = r.count(r.u32(), 1);
	r.expect(items > 0, "fixture items");
	for (uint32_t i = 0; i < items; i++)
		if (r.b8()) r.skip(28);
	uint32_t boxes = r.count(r.u32(), 17);
	r.skip(4 + 16);
	r.skip((size_t)boxes * 17);
}

void SkipProbes(Reader &r) {
	r.expect(r.u32() == 0 && r.u32() == 0, "probe registry");
	r.expect(r.u32() == 4, "probe registry");
	r.str();
	r.u32();
	uint32_t packs = r.count(r.u32(), 4);
	r.expect(packs > 0, "probe packs");
	for (uint32_t p = 0; p < packs; p++) {
		uint32_t probes = r.count(r.u32(), 60);
		for (uint32_t i = 0; i < probes; i++) {
			r.b8();
			r.u32();
			r.str();
			r.skip(28 + 32);
			if (r.b8()) {
				SkipFixtureData(r);
				r.skip(16);
				uint32_t b2 = r.count(r.u32(), 44);
				r.skip((size_t)b2 * 44);
			}
			r.skip(4 + 3 + 1 + 12 + 20 + 20);
		}
	}
}

void SkipFixtures(Reader &r) {
	r.expect(r.u32() == 0, "fixture registry");
	r.expect(r.u32() == 7874, "fixture registry");
	for (int i = 0; i < 8; i++) r.str();
	for (int side = 0; side < 2; side++) {
		r.expect(r.u32() == 3, "fixture setting");
		r.str();
		r.expect(r.u32() == 0, "fixture setting");
		uint32_t variants = r.count(r.u32(), 10);
		for (uint32_t v = 0; v < variants; v++) {
			r.str();
			r.str();
			r.b8();
			r.b8();
			SkipFixtureData(r);
		}
		r.skip(8);
	}
}

} // namespace

const char *TVWFile::Keep(const std::string &s) {
	strings_.push_back(s);
	return strings_.back().c_str();
}

bool TVWFile::verifyFormat(std::vector<char> &buf) {
	if (buf.size() < 64) return false;
	uint8_t len = (uint8_t)buf[0];
	if (len == 0 || (size_t)len + 1 > buf.size()) return false;
	std::string head = DecodeString(std::string(buf.data() + 1, len));
	return head.compare(0, 4, "Tebo") == 0;
}

TVWFile::TVWFile(std::vector<char> &buf) {
	try {
		Reader r(buf);
		r.str(); // product name ("Tebo-ictview files.")
		r.u32();
		r.str(); // customer
		r.u8();
		r.str(); // date
		r.skip(3 + 12);
		uint32_t layerCount = r.count(r.u32(), 20);
		std::vector<Layer> layers;
		layers.reserve(layerCount);
		for (uint32_t i = 0; i < layerCount; i++) layers.push_back(ReadObject(r));
		for (int k = 0; k < 4; k++) r.expect(r.u32() == 0, "after layers");

		uint32_t netCount = r.count(r.u32(), 1);
		r.expect(netCount > 0 && netCount == r.u32(), "net list");
		std::vector<const char *> nets;
		nets.reserve(netCount);
		for (uint32_t i = 0; i < netCount; i++) {
			std::string s = r.str();
			nets.push_back(Keep(s.empty() ? std::string("UNNAMED_") + std::to_string(i) : s));
		}

		SkipProbes(r);
		SkipFixtures(r);
		r.skip(68); // board settings block

		uint32_t partCount = r.count(r.u32(), 40);
		r.u32();
		for (uint32_t i = 0; i < partCount; i++) {
			std::string name = r.str();
			int32_t bx0 = r.s32(), by0 = r.s32(), bx1 = r.s32(), by1 = r.s32();
			r.skip(8 + 4 + 4); // centre, angle, decal
			r.u32();           // part type
			r.expect(r.u32() == 0, "part record");
			r.s32(); // height
			bool hasSerial    = r.b8();
			std::string value = r.str();
			r.str();
			r.str();
			std::string desc = r.str();
			if (hasSerial) {
				r.str();
				r.expect(r.u32() == 0, "part serial");
			}
			uint32_t pinCount = r.count(r.u32(), 17);
			uint32_t layerIdx = r.u32();
			r.expect(r.u32() == 0, "part record tail");

			const Layer *L = layerIdx < layers.size() ? &layers[layerIdx] : nullptr;
			BRDPart part;
			part.name    = Keep(name);
			part.mfgcode = value;
			if (!desc.empty() && desc != value) part.mfgcode += "  [" + desc + "]";
			part.mounting_side = (L && L->ltype == 2) ? BRDPartMountingSide::Bottom : BRDPartMountingSide::Top;
			part.part_type     = BRDPartType::SMD;
			part.p1            = BRDPoint(bx0 / 100, by0 / 100);
			part.p2            = BRDPoint(bx1 / 100, by1 / 100);

			bool allHoles = pinCount > 0;
			for (uint32_t k = 0; k < pinCount; k++) {
				uint32_t handle = r.u32();
				r.expect(r.u32() == 0, "pin record");
				r.u32(); // id
				std::string pname = r.str();
				r.expect(r.u32() == 0, "pin record tail");

				BRDPin pin;
				pin.part = parts.size() + 1;
				pin.snum = Keep(pname);
				pin.name = pin.snum;
				pin.side = part.mounting_side == BRDPartMountingSide::Bottom ? BRDPinSide::Bottom : BRDPinSide::Top;
				uint32_t padIdx = handle / 8;
				if (L && padIdx < L->pads.size()) {
					const Pad &pad = L->pads[padIdx];
					pin.pos        = BRDPoint(pad.x / 100, pad.y / 100);
					if (pad.net >= 0 && (uint32_t)pad.net < nets.size()) pin.net = nets[pad.net];
					if (!pad.hole) allHoles = false;
				} else {
					// pad not found: put the pin at the part centre, unconnected
					pin.pos  = BRDPoint((bx0 + bx1) / 200, (by0 + by1) / 200);
					allHoles = false;
				}
				pins.push_back(pin);
			}
			if (allHoles) part.part_type = BRDPartType::ThroughHole;
			part.end_of_pins = pins.size();
			parts.push_back(part);
		}
		// decals and the rest are not needed

		if (parts.empty() || pins.empty()) throw std::runtime_error("TVW: no parts found");
		num_parts  = parts.size();
		num_pins   = pins.size();
		num_nails  = 0;
		num_format = 0;
		valid      = true;
	} catch (const std::exception &e) {
		error_msg = e.what();
		valid     = false;
	}
}
