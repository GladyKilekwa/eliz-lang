#pragma once

namespace eliz {
    class Module;

    bool debug(std::string label)
    {
        DEBUG << "ELIZ-CHECKPOINT: " << label << "\n";
        return true;
    }
}