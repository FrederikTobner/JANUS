/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
 *                                                                           *
 * This file is part of JANUS.                                               *
 *                                                                           *
 * Permission to use, copy, modify, and distribute this software and its     *
 * documentation under the terms of the GNU Affero General Public License is *
 * hereby granted.                                                           *
 * No representations are made about the suitability of this software for    *
 * any purpose.                                                              *
 * It is provided "as is" without express or implied warranty.               *
 * See the <https://www.gnu.org/licenses/agpl-3.0.en.html>                   *
 * GNU Affero General Public License                                         *
 * License for more details.                                                 *
 ****************************************************************************/

/**
 * @file codegen.h
 * @brief C code generation for font data: a header and a source file.
 *
 * The header holds the dimension macros and an extern declaration of the glyph
 * table; the source file holds its one definition. A table defined in a header
 * would be duplicated into every file that includes it.
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "psf.h"

#include <stdio.h>

/**
 * @brief Generate the C header: dimension macros and the glyph table declaration.
 *
 * @param out          Output file stream
 * @param font         Parsed font data
 * @param prefix       Symbol prefix (e.g., "terminus" generates TERMINUS_WIDTH, terminus_glyphs, etc.)
 * @param source_name  Name of the font file the data comes from, recorded in the file comment
 */
void codegen_write_header(FILE * out, struct psf_font const * font, char const * prefix, char const * source_name);

/**
 * @brief Generate the C source file: the one definition of the glyph table.
 *
 * @param out             Output file stream
 * @param font            Parsed font data
 * @param prefix          Symbol prefix, as passed to codegen_write_header()
 * @param source_name     Name of the font file the data comes from, recorded in the file comment
 * @param header_include  How the source includes the generated header, with its delimiters,
 *                        e.g. "\"terminus.h\"" or "<arch/shared/drivers/terminus.h>"
 */
void codegen_write_source(FILE * out,
                          struct psf_font const * font,
                          char const * prefix,
                          char const * source_name,
                          char const * header_include);

#endif /* CODEGEN_H */
