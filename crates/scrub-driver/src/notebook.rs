//! `.scrubnb` text format (FORMATS 5): `#%% markdown` / `#%% code` cells after a `#%% scrub-notebook v1` header.

#[derive(Clone, Debug, PartialEq)]
pub struct Cell {
    pub code: bool,
    pub text: String,
}

pub fn parse(text: &str) -> Result<Vec<Cell>, String> {
    let mut lines = text.trim_start_matches('\u{feff}').lines();
    match lines.next() {
        Some(h) if h.trim().starts_with("#%% scrub-notebook") => {}
        _ => return Err("not a Scrub notebook: the first line must be '#%% scrub-notebook v1'".into()),
    }
    let mut cells: Vec<(bool, Vec<&str>)> = vec![];
    for l in lines {
        let t = l.trim_end();
        if let Some(kind) = t.strip_prefix("#%%") {
            match kind.trim() {
                "code" => cells.push((true, vec![])),
                "markdown" | "md" => cells.push((false, vec![])),
                other => return Err(format!("unknown cell type '#%% {other}'")),
            }
        } else if let Some((_, body)) = cells.last_mut() {
            body.push(l);
        } else if !t.is_empty() {
            return Err("text before the first cell".into());
        }
    }
    Ok(cells
        .into_iter()
        .map(|(code, body)| Cell { code, text: body.join("\n").trim_matches(|c| c == '\n' || c == '\r').to_string() })
        .collect())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_cells() {
        let t = "#%% scrub-notebook v1\n#%% markdown\n# Title\nSome *text*\n\n#%% code\nload \"a.csv\" as a\n\n#%% code\nover a ... end\n";
        let c = parse(t).unwrap();
        assert_eq!(c.len(), 3);
        assert!(!c[0].code);
        assert_eq!(c[0].text, "# Title\nSome *text*");
        assert_eq!(c[1], Cell { code: true, text: "load \"a.csv\" as a".into() });
        assert!(parse("load x").is_err());
        assert!(parse("#%% scrub-notebook v1\n#%% weird\n").is_err());
        assert!(parse("#%% scrub-notebook v1\nstray\n").is_err());
    }
}
