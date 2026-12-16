use std::iter::Peekable;
use std::str::Chars;

use serde_json::Value;
use sha2::{Digest, Sha256};

enum Expr {
    Number(i64),
    Negate(Box<Expr>),
    Binary(char, Box<Expr>, Box<Expr>),
}

#[derive(Debug)]
enum EvalError {
    Syntax,
    Overflow,
    DivideByZero,
}

trait Codec {
    fn encode(&self, byte: u8) -> u8;
}

struct Caesar(u8);
struct Mask(u8);

impl Codec for Caesar {
    fn encode(&self, byte: u8) -> u8 {
        byte.wrapping_add(self.0)
    }
}

impl Codec for Mask {
    fn encode(&self, byte: u8) -> u8 {
        (byte ^ self.0).rotate_left(3)
    }
}

type Input<'a> = Peekable<Chars<'a>>;

fn parse_atom(input: &mut Input) -> Result<Expr, EvalError> {
    match input.next().ok_or(EvalError::Syntax)? {
        '-' => Ok(Expr::Negate(Box::new(parse_atom(input)?))),
        '(' => {
            let inner = parse_sum(input)?;
            input.next_if_eq(&')').ok_or(EvalError::Syntax)?;
            Ok(inner)
        }
        c => {
            let mut value = c.to_digit(10).ok_or(EvalError::Syntax)? as i64;
            while let Some(d) = input.peek().and_then(|c| c.to_digit(10)) {
                input.next();
                value = value
                    .checked_mul(10)
                    .and_then(|v| v.checked_add(d as i64))
                    .ok_or(EvalError::Overflow)?;
            }
            Ok(Expr::Number(value))
        }
    }
}

fn parse_product(input: &mut Input) -> Result<Expr, EvalError> {
    let mut left = parse_atom(input)?;
    while let Some(op) = input.next_if(|c| matches!(c, '*' | '/')) {
        left = Expr::Binary(op, Box::new(left), Box::new(parse_atom(input)?));
    }
    Ok(left)
}

fn parse_sum(input: &mut Input) -> Result<Expr, EvalError> {
    let mut left = parse_product(input)?;
    while let Some(op) = input.next_if(|c| matches!(c, '+' | '-')) {
        let right = parse_product(input)?;
        left = Expr::Binary(op, Box::new(left), Box::new(right));
    }
    Ok(left)
}

#[unsafe(no_mangle)]
#[inline(never)]
fn expr_eval(expr: &Expr) -> Result<i64, EvalError> {
    match expr {
        Expr::Number(value) => Ok(*value),
        Expr::Negate(inner) => {
            expr_eval(inner)?.checked_neg().ok_or(EvalError::Overflow)
        }
        Expr::Binary(op, left, right) => {
            let (a, b) = (expr_eval(left)?, expr_eval(right)?);
            let value = match op {
                '+' => a.checked_add(b),
                '-' => a.checked_sub(b),
                '*' => a.checked_mul(b),
                _ if b == 0 => return Err(EvalError::DivideByZero),
                _ => a.checked_div(b),
            };
            value.ok_or(EvalError::Overflow)
        }
    }
}

#[unsafe(no_mangle)]
#[inline(never)]
extern "C" fn fletcher32(data: *const u16, count: usize) -> u32 {
    let words = unsafe { std::slice::from_raw_parts(data, count) };
    let (low, high) = words.iter().fold((0u32, 0u32), |(a, b), w| {
        let a = (a + *w as u32) % 65535;
        (a, (a + b) % 65535)
    });
    high << 16 | low
}

#[unsafe(no_mangle)]
#[inline(never)]
extern "C" fn collatz_peak(start: u64, steps: &mut u32) -> u64 {
    let (mut n, mut peak) = (start, start);
    *steps = 0;
    while n > 1 {
        n = if n % 2 == 0 { n / 2 } else { n.saturating_mul(3) | 1 };
        peak = peak.max(n);
        *steps += 1;
        if *steps == 1000 {
            break;
        }
    }
    peak
}

#[unsafe(no_mangle)]
#[inline(never)]
extern "C" fn month_days(month: usize, leap: bool) -> u32 {
    const DAYS: [u32; 12] = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    DAYS[month - 1] + (leap && month == 2) as u32
}

#[unsafe(no_mangle)]
#[inline(never)]
fn encode_all(codecs: &[Box<dyn Codec>], data: &mut [u8]) {
    for byte in data.iter_mut() {
        *byte = codecs.iter().fold(*byte, |b, codec| codec.encode(b));
    }
}

#[unsafe(no_mangle)]
#[inline(never)]
fn config_port(text: &str) -> Option<u16> {
    let doc: Value = serde_json::from_str(text).ok()?;
    let port = doc.get("server")?.get("port")?.as_u64()?;
    u16::try_from(port).ok().filter(|p| *p != 0)
}

#[unsafe(no_mangle)]
#[inline(never)]
fn digest_hex(data: &[u8]) -> String {
    let digest = Sha256::digest(data);
    digest.iter().map(|b| format!("{b:02x}")).collect()
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let [_, json, formula, text] = args.as_slice() else {
        eprintln!("usage: sample <json> <formula> <text>");
        std::process::exit(2);
    };

    let mut input = formula.chars().peekable();
    let value = parse_sum(&mut input).and_then(|expr| expr_eval(&expr));
    println!("eval {value:?}");
    println!("port {:?}", config_port(json));
    println!("sha256 {}", digest_hex(text.as_bytes()));

    let codecs: Vec<Box<dyn Codec>> =
        vec![Box::new(Caesar(args.len() as u8)), Box::new(Mask(0x5a))];
    let mut data = text.clone().into_bytes();
    encode_all(&codecs, &mut data);
    println!("encoded {data:02x?}");

    let words: Vec<u16> = text.encode_utf16().collect();
    let mut steps = 0;
    let peak = collatz_peak(words.len() as u64 + 20, &mut steps);
    println!("fletcher {:08x}", fletcher32(words.as_ptr(), words.len()));
    println!("collatz {peak} {steps}");
    println!("days {}", month_days(words.len() % 12 + 1, true));
}
