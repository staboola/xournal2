#include "GraphErrorMessages.h"

#include "graph/engine/ParseError.h"  // for ParseError, ParseErrorCode
#include "util/i18n.h"                // for _, _F, FS

namespace xoj::graph::gui {

std::string toMessage(const ParseError& error) {
    using C = ParseErrorCode;
    const std::string& d = error.detail;
    switch (error.code) {
        case C::UnexpectedCharacter:
            return FS(_F("Unexpected character \"{1}\"") % d);
        case C::UnexpectedToken:
            return d.empty() ? std::string(_("Unexpected symbol")) : FS(_F("Unexpected \"{1}\"") % d);
        case C::UnexpectedEnd:
            return _("The expression is incomplete");
        case C::UnbalancedParen:
            return _("Brackets do not match");
        case C::UnbalancedAbs:
            return _("Missing closing \"|\"");
        case C::UnknownFunction:
            return FS(_F("Unknown function \"{1}\"") % d);
        case C::WrongArgCount:
            return FS(_F("Wrong number of arguments for \"{1}\"") % d);
        case C::FunctionNeedsParens:
            return FS(_F("\"{1}\" needs brackets around its arguments, e.g. {1}(a, b)") % d);
        case C::EmptyInput:
            return _("The expression is empty");
        case C::TooManyEquals:
            return _("Only one \"=\" is allowed");
        case C::BadNumber:
            return FS(_F("Invalid number \"{1}\"") % d);
        case C::ExpressionTooDeep:
            return _("The expression is too long or nested too deeply");
        case C::InequalityNotSupported:
            return _("Inequalities are not supported yet");
        case C::NothingToPlot:
            return _("Nothing to plot: the equation contains neither x nor y");
        case C::CircularDefinition:
            return FS(_F("\"{1}\" is defined in terms of itself") % d);
        case C::DuplicateDefinition:
            return FS(_F("\"{1}\" is defined more than once") % d);
    }
    return _("Invalid expression");
}

}  // namespace xoj::graph::gui
