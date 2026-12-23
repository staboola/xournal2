/*
 * Xournal++
 *
 * Translated messages for the error codes of the graph engine
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string

namespace xoj::graph {
struct ParseError;
}

namespace xoj::graph::gui {
/// The only place where engine errors are turned into translated text
std::string toMessage(const xoj::graph::ParseError& error);
}  // namespace xoj::graph::gui
