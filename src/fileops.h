// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QString>

#include <atomic>
#include <functional>

/**
 * Low-level moves. Each call either completes or leaves everything as it was:
 * no overwriting, no partial copies, no lost originals.
 *
 * Functions return an empty string on success, otherwise an error message.
 */
namespace FileOps
{
using ProgressCallback = std::function<void(qint64 bytesDone)>;

/// Same-drive rename only. Never overwrites, never falls back to copying.
QString moveFile(const QString &from, const QString &to);

/**
 * Renames, or across drives: copy to a temp file next to the target, verify,
 * rename into place, then remove the original.
 *
 * Setting *cancel aborts a copy and leaves the original alone. Thread-safe.
 */
QString moveFileAnywhere(const QString &from, const QString &to, const std::atomic_bool *cancel = nullptr, const ProgressCallback &progress = {});

/// Verified copy; "to" must not exist. Public mainly for the tests.
QString copyVerified(const QString &from, const QString &to, const std::atomic_bool *cancel = nullptr, const ProgressCallback &progress = {});
}
