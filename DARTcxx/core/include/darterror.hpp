#pragma once
#include <string>

namespace DART {

enum class ErrorType {
    NODETABLE,
    DATA
};

struct Error {
    ErrorType   EType;
    std::string Msg;
};

}
