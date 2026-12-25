// Block-letter font — ported from the owner's terminal lyrics tool "lyricsooo"
// (~/Projects/cli-tools/lyrics-tool/src/lyrics_tool/fonts.py BLOCK_LETTERS +
// visualizer_display.py packing). Each character is 5 rows of full-block (█) and
// space cells; rendered into a monospace Text at a large size, the blocks tile
// into big chunky letters — the terminal karaoke look, transplanted into QML.
.pragma library

var H = 5;

var GLYPHS = {
    'A': ["  ███  ", " ██ ██ ", "███████", "██   ██", "██   ██"],
    'B': ["██████ ", "██   ██", "██████ ", "██   ██", "██████ "],
    'C': [" █████ ", "██   ██", "██     ", "██   ██", " █████ "],
    'D': ["██████ ", "██   ██", "██   ██", "██   ██", "██████ "],
    'E': ["███████", "██     ", "█████  ", "██     ", "███████"],
    'F': ["███████", "██     ", "█████  ", "██     ", "██     "],
    'G': [" █████ ", "██     ", "██  ███", "██   ██", " █████ "],
    'H': ["██   ██", "██   ██", "███████", "██   ██", "██   ██"],
    'I': ["████", " ██ ", " ██ ", " ██ ", "████"],
    'J': ["     ██", "     ██", "     ██", "██   ██", " █████ "],
    'K': ["██   ██", "██  ██ ", "█████  ", "██  ██ ", "██   ██"],
    'L': ["██     ", "██     ", "██     ", "██     ", "███████"],
    'M': ["██   ██", "███ ███", "███████", "██ █ ██", "██   ██"],
    'N': ["██   ██", "███  ██", "████ ██", "██ ████", "██   ██"],
    'O': [" █████ ", "██   ██", "██   ██", "██   ██", " █████ "],
    'P': ["██████ ", "██   ██", "██████ ", "██     ", "██     "],
    'Q': [" █████ ", "██   ██", "██   ██", "██  ███", " ██████"],
    'R': ["██████ ", "██   ██", "██████ ", "██  ██ ", "██   ██"],
    'S': [" █████ ", "██     ", " █████ ", "     ██", " █████ "],
    'T': ["███████", "  ██   ", "  ██   ", "  ██   ", "  ██   "],
    'U': ["██   ██", "██   ██", "██   ██", "██   ██", " █████ "],
    'V': ["██   ██", "██   ██", "██   ██", " ██ ██ ", "  ███  "],
    'W': ["██   ██", "██   ██", "██ █ ██", "███████", "███ ███"],
    'X': ["██   ██", " ██ ██ ", "  ███  ", " ██ ██ ", "██   ██"],
    'Y': ["██   ██", " ██ ██ ", "  ███  ", "  ██   ", "  ██   "],
    'Z': ["███████", "    ██ ", "  ███  ", " ██    ", "███████"],
    ' ': ["    ", "    ", "    ", "    ", "    "],
    '0': [" █████ ", "██   ██", "██   ██", "██   ██", " █████ "],
    '1': ["  ██   ", " ███   ", "  ██   ", "  ██   ", "███████"],
    '2': [" █████ ", "██   ██", "   ███ ", " ██    ", "███████"],
    '3': [" █████ ", "██   ██", "  ████ ", "██   ██", " █████ "],
    '4': ["██   ██", "██   ██", "███████", "     ██", "     ██"],
    '5': ["███████", "██     ", "██████ ", "     ██", "██████ "],
    '6': [" █████ ", "██     ", "██████ ", "██   ██", " █████ "],
    '7': ["███████", "     ██", "    ██ ", "   ██  ", "  ██   "],
    '8': [" █████ ", "██   ██", " █████ ", "██   ██", " █████ "],
    '9': [" █████ ", "██   ██", " ██████", "     ██", " █████ "],
    '[': ["███", "██ ", "██ ", "██ ", "███"],
    ']': ["███", " ██", " ██", " ██", "███"],
    "'": ["██", "██", "  ", "  ", "  "],
    ',': ["  ", "  ", "  ", "██", "█ "],
    '.': ["  ", "  ", "  ", "  ", "██"],
    '!': ["██", "██", "██", "  ", "██"],
    '?': [" ███ ", "█   █", "   █ ", "     ", "  █  "],
    '-': ["      ", "      ", "██████", "      ", "      "],
    '(': [" ██", "██ ", "██ ", "██ ", " ██"],
    ')': ["██ ", " ██", " ██", " ██", "██ "],
    ':': ["  ", "██", "  ", "██", "  "],
    ';': ["  ", "██", "  ", "██", "█ "],
    '/': ["    ██", "   ██ ", "  ██  ", " ██   ", "██    "],
    '"': ["██ ██", "██ ██", "     ", "     ", "     "],
    '&': [" ███  ", "█   █ ", " ███  ", "█ █ █ ", " ███ █"],
    '+': ["  ██  ", "  ██  ", "██████", "  ██  ", "  ██  "]
};

var SPACE_W = GLYPHS[' '][0].length;  // blank-cell width used for gaps/unknowns

// Render one row of words (each word's letters joined, words separated by a
// blank glyph) into H strings. Mirrors _render_block_line in the Python tool.
function _renderRow(words) {
    var lines = [];
    for (var i = 0; i < H; i++) lines.push("");
    for (var wi = 0; wi < words.length; wi++) {
        if (wi > 0) {
            for (var g = 0; g < H; g++) lines[g] += _spaces(SPACE_W + 1);
        }
        var word = words[wi];
        for (var ci = 0; ci < word.length; ci++) {
            var ch = word[ci];
            var glyph = GLYPHS[ch];
            if (glyph === undefined) {                 // unknown char -> blank
                for (var u = 0; u < H; u++) lines[u] += _spaces(SPACE_W + 1);
                continue;
            }
            for (var r = 0; r < H; r++) {
                var cell = r < glyph.length ? glyph[r] : _spaces(glyph[0].length);
                lines[r] += cell + " ";
            }
        }
    }
    return lines;
}

function _spaces(n) {
    var s = "";
    for (var i = 0; i < n; i++) s += " ";
    return s;
}

function _rowWidth(words) {
    var lines = _renderRow(words);
    var w = 0;
    for (var i = 0; i < lines.length; i++) w = Math.max(w, lines[i].length);
    return w;
}

// Letters without a decomposition that still have an obvious stand-in.
var FOLD = {
    "\u2018": "'", "\u2019": "'", "\u02bc": "'", "`": "'", "\u00b4": "'",
    "\u201c": '"', "\u201d": '"', "\u201e": '"', "\u00ab": '"', "\u00bb": '"',
    "\u2010": "-", "\u2011": "-", "\u2012": "-", "\u2013": "-", "\u2014": "-",
    "\u00df": "ss", "\u00e6": "ae", "\u00c6": "AE", "\u0153": "oe", "\u0152": "OE",
    "\u00f8": "o", "\u00d8": "O", "\u0142": "l", "\u0141": "L", "\u0111": "d", "\u0110": "D",
    "\u0131": "i", "\u00bf": "", "\u00a1": ""
};

// "Déjà vu" -> "DEJA VU". Only Latin letters lose their marks: in Arabic or Hindi
// they are part of the spelling, and those lines are not drawn in blocks anyway.
function fold(text) {
    var out = "";
    var src = String(text);
    for (var i = 0; i < src.length; i++) {
        var ch = src[i];
        if (FOLD[ch] !== undefined) { out += FOLD[ch]; continue; }
        var base = ch.normalize("NFKD");
        out += base.charCodeAt(0) < 128 ? base.replace(/[\u0300-\u036f]/g, "") : ch;
    }
    return out.toUpperCase();
}

// Punctuation, arrows, notes, emoji: fine to leave out. (By range, because QML's
// JavaScript engine accepts \p{L} in a pattern but never matches it.)
function _isSymbol(code) {
    return code < 0xC0 || (code >= 0x2000 && code < 0x2C00) || (code >= 0x3000 && code < 0x3005)
        || (code >= 0xD800 && code < 0xF900) || (code >= 0xFE00 && code < 0xFE10);
}

// Whether the font can spell `text`. Without this check a line in Korean, Arabic
// or Greek came out as an empty panel.
function covers(text) {
    var t = fold(text), any = false;
    for (var i = 0; i < t.length; i++) {
        if (GLYPHS[t[i]] !== undefined) any = any || t[i] !== " ";
        else if (!_isSymbol(t.charCodeAt(i))) return false;
    }
    return any;
}

// Pack `text` into stacked block-letter rows that each fit within `cols` glyph
// columns, greedily by word; word-rows are separated by a blank line. Mirrors
// _pack_block_lines. Returns { lines, words }: the grid as an array of strings
// (one per pixel-row), and for every word its place in it, { row, from, to }.
// The grid is painted cell-by-cell on a Canvas (see LyricsPanel) rather than set
// as Text, so the blocks are always crisp — a monospace font tiles █ unevenly at
// fractional sizes and garbles letters with internal counters (O, M, E).
function layout(text, cols) {
    // Symbols without a glyph (a trailing ♪, an emoji) would leave holes. A word
    // that is nothing else keeps an empty slot, so word counts match the lyric's.
    var words = String(text).split(/\s+/).filter(function (w) { return w.length > 0; })
        .map(function (w) {
            return fold(w).split("").filter(function (c) { return GLYPHS[c] !== undefined; }).join("");
        });
    var out = { lines: [], words: [] };
    if (words.length === 0) return out;

    var rows = [], current = [];
    for (var i = 0; i < words.length; i++) {
        var trial = current.concat([words[i]]);
        if (current.length > 0 && _rowWidth(trial) > cols) {
            rows.push(current);
            current = [words[i]];
        } else {
            current = trial;
        }
    }
    if (current.length > 0) rows.push(current);

    for (var ri = 0; ri < rows.length; ri++) {
        if (ri > 0) out.lines.push("");                 // blank separator between rows
        var top = out.lines.length;
        for (var w = 0; w < rows[ri].length; w++) {
            var to = _rowWidth(rows[ri].slice(0, w + 1));
            out.words.push({ row: top, from: to - _rowWidth([rows[ri][w]]), to: to });
        }
        var rendered = _renderRow(rows[ri]);
        for (var k = 0; k < rendered.length; k++) out.lines.push(rendered[k]);
    }
    return out;
}
