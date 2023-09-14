fn getM() -> i32
{
    56
}

fn getN() -> i32
{
    56 - getM()
}


fn main()
{
    let mut ctr: i32 = getN();
    getM() / ctr;
}