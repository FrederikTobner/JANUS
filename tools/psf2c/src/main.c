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
 * @file main.c
 * @brief PSF to C converter - entry point.
 *
 * Usage: psf2c <input.psf> <output.h> <output.c> [prefix] [OPTIONS]
 *
 * Converts PSF (PC Screen Font) files to a C header and source file for use in
 * the kernel. Supports PSF1 and PSF2 formats, including gzip-compressed files
 * (.psf.gz).
 */

#include "codegen.h"
#include "file_io.h"
#include "psf.h"

#include <clap/clap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/// Return the part of @p path after its last '/'.
static char const * psf2c_basename(char const * path);

static struct clap_arg const ARGS[] = {
    CLAP_POSITIONAL("input", "FILE", "Input PSF font file (.psf or .psf.gz)"),
    CLAP_POSITIONAL("header", "FILE", "Output C header file (dimension macros, table declaration)"),
    CLAP_POSITIONAL("source", "FILE", "Output C source file (table definition)"),
    CLAP_POSITIONAL_OPT("prefix", "STRING", "Symbol prefix for generated identifiers", "font"),
    CLAP_OPTION(
        "include-as", 'i', "PATH", "Include the header as <PATH> in the source file (default: \"<header file name>\")"),
    CLAP_FLAG("verbose", 'v', "Print font information after conversion"),
};

static struct clap_parser const PARSER = {
    .name = "psf2c",
    .version = "0.2.0",
    .about = "Convert a PSF font file to a C header and source file for use in the kernel",
    .args = ARGS,
    .nargs = (int32_t) (sizeof ARGS / sizeof *ARGS),
};

int main(int argc, char * argv[])
{
    struct clap_result * result = clap_parse(&PARSER, argc, argv);

    char const * input_path = clap_get(result, &PARSER, "input");
    char const * header_path = clap_get(result, &PARSER, "header");
    char const * source_path = clap_get(result, &PARSER, "source");
    char const * prefix = clap_get(result, &PARSER, "prefix");
    char const * include_as = clap_get(result, &PARSER, "include-as");
    bool verbose = clap_flag(result, &PARSER, "verbose");

    // Safe to free immediately: pointers remain valid (into argv or static defaults).
    clap_result_free(result);

    /* How the source file includes the header, with its delimiters */
    char header_include[512];
    if (include_as != NULL) {
        snprintf(header_include, sizeof(header_include), "<%s>", include_as);
    } else {
        snprintf(header_include, sizeof(header_include), "\"%s\"", psf2c_basename(header_path));
    }
    char const * source_name = psf2c_basename(input_path);

    /* Load file (with automatic gzip detection) */
    uint8_t * file_data = NULL;
    size_t file_size = 0;
    if (file_load(input_path, &file_data, &file_size) != 0) {
        return 1;
    }

    /* Parse PSF data */
    struct psf_font font;
    if (psf_parse(file_data, file_size, &font) != 0) {
        free(file_data);
        return 1;
    }
    free(file_data);

    if (verbose) {
        printf("Font info: %ux%u, %u glyphs, %u bytes/glyph\n",
               font.width,
               font.height,
               font.numglyphs,
               font.bytesperglyph);
    }

    /* Generate output */
    FILE * fp_header = fopen(header_path, "w");
    if (!fp_header) {
        fprintf(stderr, "error: cannot open output file '%s'\n", header_path);
        psf_free(&font);
        return 1;
    }
    codegen_write_header(fp_header, &font, prefix, source_name);
    fclose(fp_header);

    FILE * fp_source = fopen(source_path, "w");
    if (!fp_source) {
        fprintf(stderr, "error: cannot open output file '%s'\n", source_path);
        psf_free(&font);
        return 1;
    }
    codegen_write_source(fp_source, &font, prefix, source_name, header_include);
    fclose(fp_source);

    printf("Generated: %s, %s\n", header_path, source_path);

    psf_free(&font);
    return 0;
}

static char const * psf2c_basename(char const * path)
{
    char const * slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}
