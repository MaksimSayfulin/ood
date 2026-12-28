export class DomainError extends Error {
  public readonly msg: string
  
  constructor(message: string) {
    super(message)
    this.name = new.target.name
    this.msg = message

    Object.setPrototypeOf(this, new.target.prototype)
  }
}
