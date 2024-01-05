#pragma once

namespace eliz {
    bool debug(std::string label)
    {
        DEBUG << "ELIZ-CHECKPOINT: " << label << "\n";
        return true;
    }
}