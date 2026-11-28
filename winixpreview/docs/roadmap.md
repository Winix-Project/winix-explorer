# Development sequence

The 0.1 series establishes the reusable host API, sandboxed worker protocol, broad library-driven format families, native Winix Explorer F8 integration and reproducible tests.

The current Winix Explorer adapter targets Debian's Winix Explorer 25.04.3. Compatibility work includes packaging from a clean checkout, testing additional Winix Explorer versions and measuring startup and rendering across more fixtures. Format work includes natural comic-page ordering, richer EPUB layout and additional image and document engines.

Word, PowerPoint and Excel previews run inside the existing sandbox. Expand Office fixture coverage for Arabic text, embedded fonts, styled spreadsheets and damaged or encrypted files.

Other file managers can use the public Qt widget, an inspection-process adapter or a future toolkit-specific view backed by the same bounded protocol. Track each host adapter's supported versions and test its selection, visibility and cancellation behavior independently.

Release acceptance requires a clean build, passing protocol/widget/content tests on the target environment, a passing host smoke test, correct F8/F11 behavior, documented runtime dependencies and an accurate distinction between advertised and fixture-tested format support.

## Proposal for 0.2

### Word preview on the host background

The proposed Settings option for DOC and DOCX would be disabled by default and draw unfilled page areas in the host panel's background color. Resolve automatic text and lighten dark text with poor contrast against its actual background before DocBoss rasterizes the page. Keep the color adjustment scoped to text so images, shapes and document fills retain their colors.

Prototype the proposed HSL saturation inversion `S′ = 100% − S`, keeping the hue fixed. The example red goes from 90% to 10% saturation, and the example green from 80% to 20%. Evaluate the result against the actual background and raise HSL lightness `L` as needed to make dark text legible. Saturation changes how vivid a color is, while lightness controls how close it is to black or white. Check automatic black, explicitly colored text and text over shaded cells in light and dark themes. [HSL definition](https://www.w3.org/TR/css-color/#the-hsl-notation)
