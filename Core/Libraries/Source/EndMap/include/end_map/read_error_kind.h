#pragma once

// Why EndMapReader refused a file: a format error (END-TRIGGERS-DESIGN.md 10.1).

namespace end_map {

    enum class ReadErrorKind {
        // Bigger than ReadLimits::maximumFileSize.
        fileTooLarge,

        // Not an SQLite database as this format writes it: too short, no "SQLite format 3" magic, a
        // page size other than Format::pageSize, a size that is no whole number of pages, a WAL file.
        badHeader,

        // An SQLite database, but not an END map (PRAGMA application_id).
        wrongApplicationId,

        // An END map of a format version this library does not read (PRAGMA user_version): newer than
        // Format::version, a map of a newer END (END @feature fnc12 17/12/2026, FormatVersionRule).
        unsupportedVersion,

        // SQLite found the database malformed (quick_check, or an error while reading).
        corrupt,

        // A table, index, view or trigger that version does not define, one missing, or a table whose
        // columns differ.
        schemaMismatch,

        // A value longer than ReadLimits::maximumValueSize.
        valueTooLarge,

        // A value of the wrong type, or content that breaks a rule of ContentChecker.
        badValue,
    };
}
