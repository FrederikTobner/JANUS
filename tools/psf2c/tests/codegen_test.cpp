/*****************************************************************************
 * Copyright (C) 2026 by Frederik Tobner                                     *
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
 * @file codegen_test.cpp
 * @brief Tests for C header code generation.
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

extern "C" {
#include "codegen.h"
#include "psf.h"
}

class CodegenTest : public ::testing::Test
{
  protected:
    psf_font_t font{};
    std::string temp_file;
    FILE * output_file = nullptr;

    void SetUp() override
    {
        // Create a temp file
        temp_file = "/tmp/psf2c_codegen_test_XXXXXX";
        int fd = mkstemp(temp_file.data());
        if (fd != -1) {
            close(fd);
        }
    }

    void TearDown() override
    {
        if (output_file) {
            fclose(output_file);
            output_file = nullptr;
        }
        if (!temp_file.empty()) {
            std::remove(temp_file.c_str());
        }
        if (font.glyphs) {
            free(font.glyphs);
        }
    }

    std::string ReadOutput()
    {
        std::ifstream ifs(temp_file);
        std::stringstream buffer;
        buffer << ifs.rdbuf();
        return buffer.str();
    }

    /// @brief Generate the header for @p font with @p prefix and return it as a string.
    std::string GenerateHeader(char const * prefix)
    {
        if (!OpenOutput()) {
            return {};
        }
        codegen_write_header(output_file, &font, prefix, "test.psf");
        return CloseAndRead();
    }

    /// @brief Generate the source file for @p font with @p prefix and return it as a string.
    std::string GenerateSource(char const * prefix, char const * header_include = "\"font.h\"")
    {
        if (!OpenOutput()) {
            return {};
        }
        codegen_write_source(output_file, &font, prefix, "test.psf", header_include);
        return CloseAndRead();
    }

    bool OpenOutput()
    {
        output_file = fopen(temp_file.c_str(), "w");
        EXPECT_NE(output_file, nullptr) << "fopen failed for: " << temp_file;
        return output_file != nullptr;
    }

    std::string CloseAndRead()
    {
        fclose(output_file);
        output_file = nullptr;
        return ReadOutput();
    }

    void SetupSimpleFont()
    {
        font.width = 8;
        font.height = 16;
        font.numglyphs = 2;
        font.bytesperglyph = 16;
        font.glyphs = static_cast<uint8_t *>(calloc(font.numglyphs, font.bytesperglyph));
    }
};

TEST_F(CodegenTest, HeaderHasGuard)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateHeader("testfont");

    // Assert
    EXPECT_THAT(output, ::testing::HasSubstr("#ifndef TESTFONT_H"));
    EXPECT_THAT(output, ::testing::HasSubstr("#define TESTFONT_H"));
    EXPECT_THAT(output, ::testing::HasSubstr("#endif /* TESTFONT_H */"));
}

TEST_F(CodegenTest, HeaderDefinesDimensionMacros)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateHeader("myfont");

    // Assert
    EXPECT_THAT(output, ::testing::HasSubstr("#define MYFONT_WIDTH 8"));
    EXPECT_THAT(output, ::testing::HasSubstr("#define MYFONT_HEIGHT 16"));
    EXPECT_THAT(output, ::testing::HasSubstr("#define MYFONT_GLYPH_COUNT 2"));
    EXPECT_THAT(output, ::testing::HasSubstr("#define MYFONT_BYTES_PER_GLYPH 16"));
}

TEST_F(CodegenTest, HeaderOnlyDeclaresTheTable)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateHeader("font");

    // Assert: an extern declaration in east-const style, and no glyph data
    EXPECT_THAT(output, ::testing::HasSubstr("extern u8 const font_glyphs[2][16];"));
    EXPECT_THAT(output, ::testing::Not(::testing::HasSubstr("0x00")));
    EXPECT_THAT(output, ::testing::Not(::testing::HasSubstr("static")));
}

TEST_F(CodegenTest, HeaderIncludesJanusTypes)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateHeader("font");

    // Assert
    EXPECT_THAT(output, ::testing::HasSubstr("#include <janus/types.h>"));
}

TEST_F(CodegenTest, SourceDefinesTheTableOnce)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateSource("font");

    // Assert: a non-static definition, so all users share one copy
    EXPECT_THAT(output, ::testing::HasSubstr("\nu8 const font_glyphs[2][16] = {"));
    EXPECT_THAT(output, ::testing::Not(::testing::HasSubstr("static")));
    EXPECT_THAT(output, ::testing::Not(::testing::HasSubstr("extern")));
}

TEST_F(CodegenTest, SourceIncludesTheHeaderAsGiven)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string quoted = GenerateSource("font", "\"font.h\"");
    std::string angled = GenerateSource("font", "<arch/shared/drivers/font.h>");

    // Assert
    EXPECT_THAT(quoted, ::testing::HasSubstr("#include \"font.h\"\n"));
    EXPECT_THAT(angled, ::testing::HasSubstr("#include <arch/shared/drivers/font.h>\n"));
}

TEST_F(CodegenTest, BothFilesNameTheFontFile)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string header = GenerateHeader("font");
    std::string source = GenerateSource("font");

    // Assert
    EXPECT_THAT(header, ::testing::HasSubstr("/// Generated by psf2c from test.psf."));
    EXPECT_THAT(source, ::testing::HasSubstr("/// Generated by psf2c from test.psf."));
}

TEST_F(CodegenTest, SourceNamesPrintableAscii)
{
    // Arrange
    font.width = 8;
    font.height = 8;
    font.numglyphs = 128;
    font.bytesperglyph = 8;
    font.glyphs = static_cast<uint8_t *>(calloc(font.numglyphs, font.bytesperglyph));

    // Act
    std::string output = GenerateSource("font");

    // Assert
    EXPECT_THAT(output, ::testing::HasSubstr("/* 0x20 ' ' */"));    // space
    EXPECT_THAT(output, ::testing::HasSubstr("/* 0x41 'A' */"));    // A
    EXPECT_THAT(output, ::testing::HasSubstr("/* 0x5C '\\\\' */")); // backslash escaped
    EXPECT_THAT(output, ::testing::HasSubstr("/* 0x27 '\\'"));      // single quote escaped
}

TEST_F(CodegenTest, SourceGivesNonPrintableGlyphsNoCharacter)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string output = GenerateSource("font");

    // Assert — glyph 0x00 must not include a character in its comment
    EXPECT_THAT(output, ::testing::HasSubstr("/* 0x00 */ {"));
}

TEST_F(CodegenTest, MacrosUseUppercasePrefix)
{
    // Arrange
    SetupSimpleFont();

    // Act
    std::string header = GenerateHeader("myLowerCase");
    std::string source = GenerateSource("myLowerCase");

    // Assert
    EXPECT_THAT(header, ::testing::HasSubstr("MYLOWERCASE_WIDTH"));  // macros use uppercase
    EXPECT_THAT(header, ::testing::HasSubstr("myLowerCase_glyphs")); // array uses original case
    EXPECT_THAT(source, ::testing::HasSubstr("myLowerCase_glyphs"));
}
