#include "ParseError.h"

namespace xoj::graph {

std::string_view toString(ParseErrorCode code) {
    switch (code) {
        case ParseErrorCode::UnexpectedCharacter:
            return "UnexpectedCharacter";
        case ParseErrorCode::UnexpectedToken:
            return "UnexpectedToken";
        case ParseErrorCode::UnexpectedEnd:
            return "UnexpectedEnd";
        case ParseErrorCode::UnbalancedParen:
            return "UnbalancedParen";
        case ParseErrorCode::UnbalancedAbs:
            return "UnbalancedAbs";
        case ParseErrorCode::UnknownFunction:
            return "UnknownFunction";
        case ParseErrorCode::WrongArgCount:
            return "WrongArgCount";
        case ParseErrorCode::FunctionNeedsParens:
            return "FunctionNeedsParens";
        case ParseErrorCode::EmptyInput:
            return "EmptyInput";
        case ParseErrorCode::TooManyEquals:
            return "TooManyEquals";
        case ParseErrorCode::BadNumber:
            return "BadNumber";
        case ParseErrorCode::ExpressionTooDeep:
            return "ExpressionTooDeep";
        case ParseErrorCode::InequalityNotSupported:
            return "InequalityNotSupported";
        case ParseErrorCode::NothingToPlot:
            return "NothingToPlot";
        case ParseErrorCode::CircularDefinition:
            return "CircularDefinition";
        case ParseErrorCode::DuplicateDefinition:
            return "DuplicateDefinition";
    }
    return "Unknown";
}

}  // namespace xoj::graph
