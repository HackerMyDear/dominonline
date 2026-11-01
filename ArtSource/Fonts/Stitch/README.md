# Stitch typography

The native interface follows the supplied Stitch design system: **Plus Jakarta
Sans Regular (400)** for body copy and **Epilogue Bold (700)** for headings.
The original variable TTFs came from the official Google Fonts repository. Each
font directory contains its original SIL Open Font License and source URL.

The static TTFs are weight instances of the original files, generated with
FontTools. The cmap of each source and instance contains the full Azerbaijani
set, including **Əə Ğğ İı Öö Şş Üü Çç**. Runtime text therefore uses one sans face
consistently instead of a serif substitution for Ə/ə.

Run `import_stitch_fonts.py` using the normal editor's `-ExecutePythonScript`
launch option to create the inline FontFace assets below
`/Game/UI/V2/Fonts/Stitch`. A `-run=pythonscript` commandlet cannot import FontFace
assets because its Slate application is not initialized. This directory is already
covered by the project's `/Game/UI/V2` always-cook rule. No network fonts or
loose TTF files are needed by Android at runtime.
