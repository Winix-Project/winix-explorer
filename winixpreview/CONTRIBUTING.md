# Contributing

Build and run the tests described in the README. Keep host adapters thin, preserve cancellation and validate worker output before using it in a UI. Document each backend's actual preview mode and its supported runtime versions.

Use small patches that include the relevant regression fixture and documentation. Test successful reading and a failure boundary. Synthetic fixtures should be small and license-clear. Keep personal documents, credentials, caches and build outputs out of the repository.

Add a short entry to the [development log](docs/development-log.md) for significant build changes, design decisions and investigations. Record the date and 24-hour time in `Africa/Tunis`. Update the README, format coverage or validation record when the change affects their instructions or claims.

For current and future Settings controls, use the shared `addSetting` row helper in `src/widgets/settingsdialog.cpp`. Keep labels aligned to the leading edge with semibold weight. Put supplementary explanations in a KDE `KContextualHelpButton` beside the relevant control, with hover, click and keyboard access, instead of permanent descriptive paragraphs. Omit help buttons when no additional explanation is needed. Keep validation errors visible in the dialog.

On a build-only machine, run the protocol and settings tests with `ctest --test-dir work/build -R '^(protocol|settings)$' --output-on-failure`. Use the actual build directory if you chose a different location. Run the full suite in a Linux user session with delegated resource controllers and Bubblewrap support. Before proposing a release, verify on the intended distribution and record the Qt/KDE versions, test results and any skipped cases. [Validation instructions](docs/validation.md#reproduction)
