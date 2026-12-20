#[macro_use]
mod common;

use scrub_lang::lexer::{is_reserved, lex, StrTok, Tok, RESERVED};

/// Compact rendering of the token stream for assertions.
fn kinds(src: &str) -> String {
    let out = lex(src);
    let mut v = Vec::new();
    for t in &out.tokens {
        v.push(match &t.tok {
            Tok::Word(w) => w.clone(),
            Tok::Int(n) => format!("#{}", n),
            Tok::Float(f) => format!("#{:?}", f),
            Tok::Str(parts) => {
                let mut s = String::from("\"");
                for p in parts {
                    match p {
                        StrTok::Lit(l) => s.push_str(l),
                        StrTok::Interp { tokens, .. } => {
                            s.push('{');
                            let inner: Vec<String> = tokens
                                .iter()
                                .filter(|t| !matches!(t.tok, Tok::Eof))
                                .map(|t| match &t.tok {
                                    Tok::Word(w) => w.clone(),
                                    Tok::Int(n) => format!("#{}", n),
                                    Tok::Str(_) => "STR".into(),
                                    other => format!("{:?}", other),
                                })
                                .collect();
                            s.push_str(&inner.join(" "));
                            s.push('}');
                        }
                    }
                }
                s.push('"');
                s
            }
            Tok::Clock(n) => format!("clock({})", n),
            Tok::Date(n) => format!("date({})", n),
            Tok::Pinned(t) => format!("pin({})", common::ty(t)),
            Tok::Plus => "+".into(),
            Tok::Minus => "-".into(),
            Tok::Star => "*".into(),
            Tok::Slash => "/".into(),
            Tok::Caret => "^".into(),
            Tok::Assign => "=".into(),
            Tok::EqEq => "==".into(),
            Tok::NotEq => "!=".into(),
            Tok::Lt => "<".into(),
            Tok::Le => "<=".into(),
            Tok::Gt => ">".into(),
            Tok::Ge => ">=".into(),
            Tok::PlusEq => "+=".into(),
            Tok::MinusEq => "-=".into(),
            Tok::StarEq => "*=".into(),
            Tok::SlashEq => "/=".into(),
            Tok::LParen => "(".into(),
            Tok::RParen => ")".into(),
            Tok::LBracket => "[".into(),
            Tok::RBracket => "]".into(),
            Tok::Comma => ",".into(),
            Tok::Colon => ":".into(),
            Tok::Semi => ";".into(),
            Tok::Dot => ".".into(),
            Tok::Newline => "NL".into(),
            Tok::Eof => "EOF".into(),
        });
    }
    v.join(" ")
}

macro_rules! lex_tests {
    ($($name:ident: $src:expr => $want:expr),* $(,)?) => {
        $( #[test] fn $name() { assert_eq!(kinds($src), $want); } )*
    };
}

lex_tests! {
    words_and_keywords: "over nq from 50" => "over nq from #50 NL EOF",
    empty_source: "" => "EOF",
    only_blank_lines: "\n\n  \n" => "EOF",
    int_plain: "12" => "#12 NL EOF",
    int_underscores: "1_000_000" => "#1000000 NL EOF",
    int_hex: "0xFF" => "#255 NL EOF",
    int_hex_lower_underscore: "0xff_ff" => "#65535 NL EOF",
    float_plain: "3.14" => "#3.14 NL EOF",
    float_leading_dot: ".5" => "#0.5 NL EOF",
    float_exponent_negative: "1e-5" => "#1e-5 NL EOF",
    float_exponent_upper: "1E5" => "#100000.0 NL EOF",
    float_exponent_plus: "2.5e+3" => "#2500.0 NL EOF",
    float_underscore: "1_0.5" => "#10.5 NL EOF",
    dot_after_name_is_field: "t.close" => "t . close NL EOF",
    dot_after_paren_is_field: "f(x).y" => "f ( x ) . y NL EOF",
    operators_compound: "+= -= *= /=" => "+= -= *= /= NL EOF",
    operators_compare: "== != <= >= < >" => "== != <= >= < > NL EOF",
    operators_arith: "a ^ b" => "a ^ b NL EOF",
    punctuation: "( ) [ ] , : ." => "( ) [ ] , : . NL EOF",
    pinned_int: "!int x = 3" => "pin(!int) x = #3 NL EOF",
    pinned_long: "!long x" => "pin(!long) x NL EOF",
    pinned_float: "!float x" => "pin(!float) x NL EOF",
    pinned_double: "!double x" => "pin(!double) x NL EOF",
    not_equal_not_pinned: "x != 3" => "x != #3 NL EOF",
    comment_dropped: "x = 5 # five" => "x = #5 NL EOF",
    comment_only_lines: "# a\n# b\nx" => "x NL EOF",
    string_plain: "\"hello\"" => "\"hello\" NL EOF",
    string_empty: "\"\"" => "\"\" NL EOF",
    string_escapes: "\"a\\tb\\\\c\\\"d\"" => "\"a\tb\\c\"d\" NL EOF",
    string_escape_brace: "\"\\{x}\"" => "\"{x}\" NL EOF",
    string_double_braces: "\"{{x}}\"" => "\"{x}\" NL EOF",
    string_interp: "\"a {x} b\"" => "\"a {x} b\" NL EOF",
    string_interp_expr: "\"{x + 1}\"" => "\"{x Plus #1}\" NL EOF",
    string_interp_nested_string: "\"{f(\"q\")}\"" => "\"{f LParen STR RParen}\" NL EOF",
    clock_two_digits: "09:30" => "clock(34200000000000) NL EOF",
    clock_seconds: "16:00:15" => "clock(57615000000000) NL EOF",
    clock_one_digit_hour: "9:30" => "clock(34200000000000) NL EOF",
    clock_fraction: "09:30:15.5" => "clock(34215500000000) NL EOF",
    date_plain: "2024-03-15" => "date(1710460800000000000) NL EOF",
    date_time: "2024-03-15 09:30" => "date(1710495000000000000) NL EOF",
    date_time_seconds: "2024-03-15 09:30:15" => "date(1710495015000000000) NL EOF",
    date_epoch: "1970-01-02" => "date(86400000000000) NL EOF",
    date_leap_day: "2024-02-29" => "date(1709164800000000000) NL EOF",
    date_then_other_word: "2024-03-15 and" => "date(1710460800000000000) and NL EOF",
    date_in_expression: "t is after 2024-03-15 09:30" => "t is after date(1710495000000000000) NL EOF",
    newline_between_statements: "a = 1\nb = 2" => "a = #1 NL b = #2 NL EOF",
    blank_lines_collapse: "a\n\n\n\nb" => "a NL b NL EOF",
    leading_blank_lines_dropped: "\n\na" => "a NL EOF",
    crlf_newlines: "a = 1\r\nb = 2\r\n" => "a = #1 NL b = #2 NL EOF",
    continue_after_operator: "x = 1 +\n 2" => "x = #1 + #2 NL EOF",
    continue_after_comma: "f(1,\n 2)" => "f ( #1 , #2 ) NL EOF",
    continue_after_open_paren: "f(\n1)" => "f ( #1 ) NL EOF",
    continue_after_open_bracket: "[\n1]" => "[ #1 ] NL EOF",
    continue_after_colon: "record t:\n a" => "record t : a NL EOF",
    continue_after_assign: "x =\n 5" => "x = #5 NL EOF",
    continue_after_and_word: "a and\n b" => "a and b NL EOF",
    continue_next_starts_and: "a\n and b" => "a and b NL EOF",
    continue_next_starts_or: "a\n or b" => "a or b NL EOF",
    continue_next_starts_where: "t\n where c" => "t where c NL EOF",
    continue_next_starts_by: "sort t\n by a" => "sort t by a NL EOF",
    continue_next_starts_on: "join a with b\n on k" => "join a with b on k NL EOF",
    continue_before_closing_paren: "f(1,\n 2\n)" => "f ( #1 , #2 ) NL EOF",
    continue_before_closing_bracket: "[1, 2\n]" => "[ #1 , #2 ] NL EOF",
    continue_over_comment_and_blank: "x = 1 +\n\n# c\n 2" => "x = #1 + #2 NL EOF",
    continue_next_and_over_blank: "a\n\n# c\n and b" => "a and b NL EOF",
    no_continue_after_plain_word: "a\nb" => "a NL b NL EOF",
    no_continue_after_end_keyword: "x = 1 +\nend" => "x = #1 + NL end NL EOF",
    no_continue_after_close_paren: "f(1)\ng" => "f ( #1 ) NL g NL EOF",
    keyword_prefix_is_not_continuation: "a\nandy" => "a NL andy NL EOF",
    keyword_prefix_by_is_not_continuation: "a\nbye" => "a NL bye NL EOF",
    comment_after_operator_continues: "x = 1 + # more\n 2" => "x = #1 + #2 NL EOF",
}

#[test]
fn comments_are_recorded_with_positions() {
    let out = lex("x = 1  # one\n# two\n  y");
    assert_eq!(out.comments.len(), 2);
    assert_eq!((out.comments[0].line, out.comments[0].col), (1, 8));
    assert_eq!((out.comments[1].line, out.comments[1].col), (2, 1));
}

#[test]
fn comment_byte_ranges_slice_the_source() {
    let src = "a # hi\n#x";
    let out = lex(src);
    assert_eq!(&src[out.comments[0].start..out.comments[0].end], "# hi");
    assert_eq!(&src[out.comments[1].start..out.comments[1].end], "#x");
}

#[test]
fn token_spans_are_one_based() {
    let out = lex("ab = 12");
    let t = &out.tokens;
    assert_eq!((t[0].span.line, t[0].span.col, t[0].span.end_line, t[0].span.end_col), (1, 1, 1, 3));
    assert_eq!((t[1].span.col, t[1].span.end_col), (4, 5));
    assert_eq!((t[2].span.col, t[2].span.end_col), (6, 8));
}

#[test]
fn token_spans_follow_lines() {
    let out = lex("a\n  b");
    assert_eq!((out.tokens[2].span.line, out.tokens[2].span.col), (2, 3));
}

#[test]
fn token_byte_offsets_slice_the_source() {
    let src = "load \"x.csv\" as nq";
    let out = lex(src);
    let texts: Vec<&str> = out.tokens.iter().filter(|t| !matches!(t.tok, Tok::Newline | Tok::Eof)).map(|t| &src[t.start..t.end]).collect();
    assert_eq!(texts, vec!["load", "\"x.csv\"", "as", "nq"]);
}

#[test]
fn columns_count_utf16_units_for_astral_characters() {
    // the emoji is two UTF-16 units wide
    let out = lex("x = \"\u{1F600}\" + y");
    let plus = out.tokens.iter().find(|t| matches!(t.tok, Tok::Plus)).unwrap();
    assert_eq!(plus.span.col, 10);
    let y = out.tokens.iter().find(|t| matches!(&t.tok, Tok::Word(w) if w == "y")).unwrap();
    assert_eq!(y.span.col, 12);
}

#[test]
fn columns_count_bmp_characters_as_one_unit() {
    let out = lex("x = \"\u{e9}\" + y");
    let plus = out.tokens.iter().find(|t| matches!(t.tok, Tok::Plus)).unwrap();
    assert_eq!(plus.span.col, 9);
}

#[test]
fn utf16_columns_after_a_comment_with_astral_characters() {
    let out = lex("# \u{1F600}\nx");
    let x = out.tokens.iter().find(|t| matches!(&t.tok, Tok::Word(_))).unwrap();
    assert_eq!((x.span.line, x.span.col), (2, 1));
    // the comment itself ends two units after the emoji start
    assert_eq!(out.comments[0].col, 1);
}

#[test]
fn tabs_count_as_one_column() {
    let out = lex("\tx");
    assert_eq!(out.tokens[0].span.col, 2);
}

#[test]
fn byte_order_mark_is_ignored() {
    let out = lex("\u{feff}x = 1");
    assert!(out.diagnostics.is_empty());
    assert_eq!(out.tokens[0].span.col, 1);
}

#[test]
fn interpolation_tokens_have_real_positions() {
    let out = lex("say \"ab {x} c\"");
    let s = out.tokens.iter().find_map(|t| if let Tok::Str(p) = &t.tok { Some(p) } else { None }).unwrap();
    match &s[1] {
        StrTok::Interp { tokens, span } => {
            assert_eq!(tokens[0].span.col, 10);
            assert_eq!((span.col, span.end_col), (9, 12));
            assert!(matches!(tokens.last().unwrap().tok, Tok::Eof));
        }
        other => panic!("{:?}", other),
    }
}

#[test]
fn date_and_clock_have_no_diagnostics() {
    let out = lex("2024-03-15 09:30 16:00:15 09:30");
    assert!(out.diagnostics.is_empty());
}

#[test]
fn reserved_word_list_matches_spec() {
    for w in ["load", "over", "jmp", "branch", "outer", "idx", "time", "clock", "tz", "stop", "end", "give", "add"] {
        assert!(is_reserved(w), "{}", w);
    }
    for w in ["close", "open", "steps", "rows", "row", "next", "prev", "python3", "percent", "pi", "nan"] {
        assert!(!is_reserved(w), "{}", w);
    }
    assert!(RESERVED.len() >= 80);
}

#[test]
fn every_reserved_word_from_the_spec_is_listed() {
    let spec = std::fs::read_to_string(common::repo_root().join("docs").join("SPEC.md")).unwrap();
    let start = spec.find("### Reserved words").expect("reserved words section");
    let block_start = spec[start..].find("```").unwrap() + start + 3;
    let block_end = spec[block_start..].find("```").unwrap() + block_start;
    for w in spec[block_start..block_end].split_whitespace() {
        assert!(is_reserved(w), "`{}` is reserved in SPEC.md but not in the lexer", w);
    }
}

// ---- lexical errors -----------------------------------------------------------------------------------

fn lex_errs(src: &str) -> Vec<String> {
    lex(src).diagnostics.iter().map(|d| format!("{}:{} [{}] {}", d.line, d.col, d.code, d.message)).collect()
}

#[test]
fn error_unterminated_string_points_at_opening_quote() {
    let e = lex_errs("x = \"abc");
    assert_eq!(e, vec!["1:5 [E_PARSE_STRING] this text is never closed: the closing `\"` is missing"]);
}

#[test]
fn error_unterminated_string_span_is_one_column_wide() {
    let d = &lex("x = \"abc").diagnostics[0];
    assert_eq!((d.col, d.end_col), (5, 6));
}

#[test]
fn error_unterminated_string_on_later_line() {
    let e = lex_errs("a = 1\n  b = \"oops\nc = 2");
    assert_eq!(e[0], "2:7 [E_PARSE_STRING] this text is never closed: the closing `\"` is missing");
}

#[test]
fn error_unterminated_interpolation() {
    let e = lex_errs("say \"a {x\"");
    assert_eq!(e[0], "1:8 [E_PARSE_INTERP] this `{` in the text is never closed");
}

#[test]
fn error_unmatched_close_brace() {
    let e = lex_errs("say \"a } b\"");
    assert_eq!(e[0], "1:8 [E_PARSE_INTERP] unmatched `}` in text");
}

#[test]
fn error_unknown_escape() {
    let e = lex_errs("say \"a\\qb\"");
    assert_eq!(e[0], "1:7 [E_PARSE_ESCAPE] unknown escape `\\q` in text");
}

#[test]
fn error_unexpected_character() {
    assert_eq!(lex_errs("x = 1 @ y"), vec!["1:7 [E_PARSE_CHAR] unexpected character `@`"]);
}

#[test]
fn error_unexpected_character_still_lexes_the_rest() {
    assert_eq!(kinds("a @ b"), "a b NL EOF");
}

#[test]
fn error_single_quote_hint() {
    let d = &lex("x = 'a'").diagnostics[0];
    assert!(d.hint.as_deref().unwrap().contains("double quotes"));
}

#[test]
fn error_lone_bang() {
    assert_eq!(lex_errs("!x")[0], "1:1 [E_PARSE_CHAR] unexpected `!x`");
}

#[test]
fn error_number_followed_by_letters() {
    assert_eq!(lex_errs("3x")[0], "1:1 [E_PARSE_NUMBER] `3x` is not a valid number");
}

#[test]
fn error_trailing_underscore_number() {
    assert_eq!(lex_errs("1_")[0], "1:1 [E_PARSE_NUMBER] `1_` is not a valid number");
}

#[test]
fn error_integer_too_big() {
    let e = lex_errs("x = 9223372036854775808");
    assert_eq!(e[0], "1:5 [E_PARSE_NUMBER] this whole number is too big for `int`");
}

#[test]
fn integer_max_is_fine() {
    assert_eq!(kinds("9223372036854775807"), "#9223372036854775807 NL EOF");
}

#[test]
fn error_hex_too_big() {
    let e = lex_errs("0xFFFFFFFFFFFFFFFF");
    assert_eq!(e[0], "1:1 [E_PARSE_NUMBER] this hexadecimal number is too big for `int`");
}

#[test]
fn error_float_overflow() {
    assert_eq!(lex_errs("1e999")[0], "1:1 [E_PARSE_NUMBER] this number is too large for `float`");
}

#[test]
fn error_clock_hour_out_of_range() {
    assert_eq!(lex_errs("x = 25:00")[0], "1:5 [E_PARSE_CLOCK] `25:00` is not a valid time of day");
}

#[test]
fn error_clock_minute_out_of_range() {
    assert_eq!(lex_errs("12:60")[0], "1:1 [E_PARSE_CLOCK] `12:60` is not a valid time of day");
}

#[test]
fn error_date_bad_month() {
    assert_eq!(lex_errs("2024-13-01")[0], "1:1 [E_PARSE_DATE] `2024-13-01` is not a real calendar date");
}

#[test]
fn error_date_feb_30() {
    assert_eq!(lex_errs("2024-02-30")[0], "1:1 [E_PARSE_DATE] `2024-02-30` is not a real calendar date");
}

#[test]
fn error_date_non_leap_feb_29() {
    assert_eq!(lex_errs("2023-02-29")[0], "1:1 [E_PARSE_DATE] `2023-02-29` is not a real calendar date");
}

#[test]
fn error_date_out_of_range() {
    let e = lex_errs("3000-01-01");
    assert_eq!(e[0], "1:1 [E_PARSE_DATE] the date `3000-01-01` is outside the supported range");
}

#[test]
fn error_datetime_bad_clock() {
    let e = lex_errs("2024-03-15 25:00");
    assert_eq!(e[0], "1:1 [E_PARSE_DATE] the time of day in `2024-03-15 25:00` is not valid");
}

#[test]
fn lexer_errors_still_yield_tokens() {
    assert_eq!(kinds("x = 25:00"), "x = clock(0) NL EOF");
}

#[test]
fn unterminated_string_still_yields_a_string_token() {
    assert_eq!(kinds("x = \"abc"), "x = \"abc\" NL EOF");
}

#[test]
fn deeply_nested_interpolation_does_not_overflow() {
    let mut s = String::new();
    for _ in 0..200 {
        s.push_str("\"{");
    }
    let out = lex(&s);
    assert!(!out.diagnostics.is_empty());
}

#[test]
fn non_ascii_identifier_is_an_error_not_a_panic() {
    let e = lex_errs("caf\u{e9} = 1");
    assert_eq!(e[0], "1:4 [E_PARSE_CHAR] unexpected character `\u{e9}`");
}

#[test]
fn days_from_civil_known_values() {
    use scrub_lang::lexer::days_from_civil;
    assert_eq!(days_from_civil(1970, 1, 1), Some(0));
    assert_eq!(days_from_civil(2000, 3, 1), Some(11017));
    assert_eq!(days_from_civil(1969, 12, 31), Some(-1));
    assert_eq!(days_from_civil(2023, 2, 29), None);
    assert_eq!(days_from_civil(2000, 2, 29), Some(11016));
    assert_eq!(days_from_civil(1900, 2, 29), None);
}
