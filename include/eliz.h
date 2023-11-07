#pragma once

namespace eliz {
    // Determines the access modifier of
    // a structure field
    enum class AccessModifier;
    bool debug(std::string label)
    {
        DEBUG << "ELIZ-CHECKPOINT: " << label << "\n";
        return true;
    }
}