class AuthorizationError extends Error {
  constructor(message: string) {
    super(message)
    this.name = "AuthorizationError"
  }
}

class NotFoundError extends Error {
  constructor(message: string) {
    super(message)
    this.name = "NotFoundError"
  }
}

class AppError extends Error {
  public readonly msg: string
  
  constructor(message: string) {
    super(message)
    this.name = new.target.name
    this.msg = message

    Object.setPrototypeOf(this, new.target.prototype)
  }
}


export {
    AuthorizationError,
    NotFoundError,
    AppError,
}