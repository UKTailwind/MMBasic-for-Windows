/* made by build.py: the modules in the exe */
extern const cmm2win_header head_git; extern char m_git_text[], m_git_textend[], m_git_data[], m_git_dataend[], m_git_bss[], m_git_bssend[];
extern const cmm2win_header head_nn; extern char m_nn_text[], m_nn_textend[], m_nn_data[], m_nn_dataend[], m_nn_bss[], m_nn_bssend[];
extern const cmm2win_header head_printer; extern char m_printer_text[], m_printer_textend[], m_printer_data[], m_printer_dataend[], m_printer_bss[], m_printer_bssend[];
extern const cmm2win_header head_sql; extern char m_sql_text[], m_sql_textend[], m_sql_data[], m_sql_dataend[], m_sql_bss[], m_sql_bssend[];
extern const cmm2win_header head_ttf; extern char m_ttf_text[], m_ttf_textend[], m_ttf_data[], m_ttf_dataend[], m_ttf_bss[], m_ttf_bssend[];
extern const cmm2win_header head_tts; extern char m_tts_text[], m_tts_textend[], m_tts_data[], m_tts_dataend[], m_tts_bss[], m_tts_bssend[];
static const Own Owns[] = {
    {"git", &head_git, m_git_text, m_git_textend, m_git_data, m_git_dataend, m_git_bss, m_git_bssend},
    {"nn", &head_nn, m_nn_text, m_nn_textend, m_nn_data, m_nn_dataend, m_nn_bss, m_nn_bssend},
    {"printer", &head_printer, m_printer_text, m_printer_textend, m_printer_data, m_printer_dataend, m_printer_bss, m_printer_bssend},
    {"sql", &head_sql, m_sql_text, m_sql_textend, m_sql_data, m_sql_dataend, m_sql_bss, m_sql_bssend},
    {"ttf", &head_ttf, m_ttf_text, m_ttf_textend, m_ttf_data, m_ttf_dataend, m_ttf_bss, m_ttf_bssend},
    {"tts", &head_tts, m_tts_text, m_tts_textend, m_tts_data, m_tts_dataend, m_tts_bss, m_tts_bssend},
    {0}
};
