.pragma library

// Colour schemes for the reading view. Each scheme sets the page background and the Silica palette of the
// reading pages, so Markion's own text and the standard components (menus, search field) use the same colours.
//   text       body text (palette.primaryColor)
//   secondary  quiet text, rules and table lines (palette.secondaryColor)
//   accent     headings, links, list markers and quote bars (palette.highlightColor)
//   code       inline code and code blocks (palette.secondaryHighlightColor)
//   selection  current search match and menu highlight (palette.highlightBackgroundColor)
//   match      other search matches (palette.highlightDimmerColor)
// Colours of the named schemes come from their published palettes (Gruvbox, Solarized, Nord, Dracula),
// with body text picked from the palette's higher-contrast shades for long reading, and a few shades darkened
// where a palette colour would be too faint as body text or behind the current search match.

var list = [
    { id: "ambience", ambience: true },
    { id: "paper", dark: false, background: "#fbfaf7", text: "#1f2328", secondary: "#5c636b",
      accent: "#0b5cad", code: "#8a3b12", selection: "#f0c85a", match: "#f7e7b0" },
    { id: "sepia", dark: false, background: "#f4ecd8", text: "#3b2f20", secondary: "#76644e",
      accent: "#8a4b08", code: "#5c4a8a", selection: "#d9b26a", match: "#ead7ae" },
    { id: "night", dark: true, background: "#1d1f23", text: "#e3e5e8", secondary: "#9aa0a8",
      accent: "#79b8ff", code: "#9fd6c2", selection: "#2f5f94", match: "#2e3d50" },
    { id: "black", dark: true, background: "#000000", text: "#d6d6d6", secondary: "#8c8c8c",
      accent: "#8ab4f8", code: "#c6a7f2", selection: "#28466e", match: "#262626" },
    { id: "gruvboxDark", dark: true, background: "#282828", text: "#ebdbb2", secondary: "#a89984",
      accent: "#fabd2f", code: "#8ec07c", selection: "#af3a03", match: "#504945" },
    { id: "gruvboxLight", dark: false, background: "#fbf1c7", text: "#3c3836", secondary: "#7c6f64",
      accent: "#af3a03", code: "#076678", selection: "#fabd2f", match: "#ebdbb2" },
    { id: "solarizedDark", dark: true, background: "#002b36", text: "#93a1a1", secondary: "#657b83",
      accent: "#268bd2", code: "#2aa198", selection: "#40378a", match: "#073642" },
    { id: "solarizedLight", dark: false, background: "#fdf6e3", text: "#073642", secondary: "#657b83",
      accent: "#1a6aa6", code: "#cb4b16", selection: "#b58900", match: "#eee8d5" },
    { id: "nord", dark: true, background: "#2e3440", text: "#e5e9f0", secondary: "#a3abbb",
      accent: "#88c0d0", code: "#a3be8c", selection: "#48668c", match: "#434c5e" },
    { id: "dracula", dark: true, background: "#282a36", text: "#f8f8f2", secondary: "#a4abd0",
      accent: "#bd93f9", code: "#50fa7b", selection: "#6272a4", match: "#44475a" }
]

function get(id) {
    for (var i = 0; i < list.length; i++) {
        if (list[i].id === id)
            return list[i]
    }
    return list[0]
}

function indexOf(id) {
    for (var i = 0; i < list.length; i++) {
        if (list[i].id === id)
            return i
    }
    return 0
}
