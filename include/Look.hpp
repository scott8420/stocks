#pragma once
// Look.hpp -- Stocks wears Cairn's look stone, always: dark glass on a deep
// gradient (resources/look.css, compiled into the gresource). install() asks
// GTK for its dark variant and loads the skin at APPLICATION priority. Call it
// before the first window exists. The names it styles live in model/Look.hpp.
namespace stocks::look {

void install();

}  // namespace stocks::look
