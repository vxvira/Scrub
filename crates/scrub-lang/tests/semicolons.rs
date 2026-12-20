// The rule that every statement that is not a block ends with `;`.
use scrub_lang::parser::parse;

fn errors(src: &str) -> Vec<String> {
    parse(src).diagnostics.iter().map(|d| format!("{}:{} {}", d.line, d.col, d.code)).collect()
}

fn ok(src: &str) {
    let e = errors(src);
    assert!(e.is_empty(), "{src:?} gave {e:?}");
}

#[test]
fn simple_statements_need_a_semicolon() {
    ok("load \"a.csv\" as px;\nx = 1;\nsay x;\n");
    assert_eq!(errors("x = 1\n"), vec!["1:6 E_PARSE_SEMI"]);
    assert_eq!(errors("load \"a.csv\" as px\n"), vec!["1:19 E_PARSE_SEMI"]);
    assert_eq!(errors("say 1\nsay 2;\n"), vec!["1:6 E_PARSE_SEMI"]);
}

#[test]
fn blocks_take_no_semicolon() {
    ok("over px from 0\n    say close;\nend\n");
    ok("when x > 1\n    say x;\notherwise\n    say 0;\nend\n");
    assert_eq!(errors("over px from 0;\n    say close;\nend\n"), vec!["1:15 E_PARSE_SEMI_BLOCK"]);
    assert_eq!(errors("over px\n    say close;\nend;\n"), vec!["3:4 E_PARSE_SEMI_BLOCK"]);
}

#[test]
fn several_statements_on_a_line_and_statements_over_several_lines() {
    ok("a = 1; b = 2; say a + b;\n");
    ok("total = 1 +\n    2 +\n    3;\n");
    ok("when x > 1 then say x;\n");
    assert_eq!(errors("when x > 1 then say x\n"), vec!["1:22 E_PARSE_SEMI"]);
}

#[test]
fn a_branch_block_ends_with_its_own_end() {
    ok("x = branch at idx + 1\n    give close;\nend\n");
    ok("x = branch at idx + 1\n    give close;\nend;\n");
    ok("hit, n = branch at idx\n    give 1, 2;\nend\nsay hit;\n");
}

#[test]
fn a_stray_semicolon_is_reported_and_comments_may_follow() {
    assert_eq!(errors(";\n"), vec!["1:1 E_PARSE_SEMI"]);
    ok("say 1; # note\n");
}

#[test]
fn the_old_syntax_can_be_migrated() {
    let out = scrub_lang::add_semicolons("load \"a.csv\" as px\nover px\n    say close # c\nend\n").unwrap();
    assert_eq!(out, "load \"a.csv\" as px;\nover px\n    say close; # c\nend\n");
    assert!(parse(&out).diagnostics.is_empty());
}
